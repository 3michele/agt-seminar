#include "experiment_driver.hpp"

#include "algorithm.hpp"
#include "instances.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

using Clock = std::chrono::steady_clock;

double seconds(Clock::time_point start, Clock::time_point end)
{
    return std::chrono::duration<double>(end - start).count();
}

int parse_integer(const char *text)
{
    std::size_t consumed = 0;
    const int value = std::stoi(text, &consumed);
    if (text[consumed] != '\0')
        throw std::invalid_argument("expected an integer");
    return value;
}

std::uint64_t parse_seed(const char *text)
{
    std::size_t consumed = 0;
    if (text[0] == '-')
        throw std::invalid_argument("seeds must be unsigned");
    const auto value = std::stoull(text, &consumed);
    if (text[consumed] != '\0')
        throw std::invalid_argument("expected an unsigned seed");
    return value;
}

double parse_accuracy(const char *text)
{
    std::size_t consumed = 0;
    const double value = std::stod(text, &consumed);
    if (text[consumed] != '\0' || !std::isfinite(value) || value <= 0 || value > 1)
        throw std::invalid_argument("require 0 < eps <= 1");
    return value;
}

void verify_result(const Matrix &matrix, const Result &result, double eps)
{
    const auto per_round = static_cast<std::uint64_t>(matrix.rows()) + matrix.cols();
    if (matrix.algo_queries() != per_round * result.iterations)
        throw std::runtime_error("query counter disagrees with executed rounds");
    if (!std::isfinite(result.direct_check_error) || result.direct_check_error > 1e-9)
        throw std::runtime_error("score gap disagrees with direct validation");
    if (result.first_crossing > 0 &&
        (result.first_queries != per_round * result.first_crossing ||
         result.first_gap > eps ||
         (result.first_crossing > 1 && result.preceding_gap <= eps)))
        throw std::runtime_error("invalid first-crossing record");
}

// RUN/POINT order is intentionally unchanged: archived CSVs remain compatible.
// See docs/CSV_FORMAT.md for fields, units and right-censoring semantics.
void write_result(
    const std::string &mode,
    const std::string &family,
    int n,
    double eps,
    int trial,
    std::uint64_t matrix_seed,
    std::uint64_t algorithm_seed,
    long long horizon10,
    long long horizon05,
    const Options &options,
    const Matrix &matrix,
    const Result &result,
    double generation,
    double runtime)
{
    std::printf(
        "RUN,%s,%s,%d,%.17g,%d,%llu,%llu,"
        "%lld,%lld,%lld,%lld,%.17g,%.17g,%llu,%llu,%.17g,%.9g,%.9g,%.17g\n",
        mode.c_str(),
        family.c_str(),
        n,
        eps,
        trial,
        static_cast<unsigned long long>(matrix_seed),
        static_cast<unsigned long long>(algorithm_seed),
        horizon10,
        horizon05,
        options.cap,
        result.first_crossing,
        result.first_gap,
        result.preceding_gap,
        static_cast<unsigned long long>(result.first_queries),
        static_cast<unsigned long long>(matrix.measurement_queries()),
        result.direct_check_error,
        generation,
        runtime,
        result.final_gap
    );

    for (const auto &point : result.gap_points) {
        std::printf(
            "POINT,%lld,%.17g,%llu\n",
            point.iteration,
            point.gap,
            static_cast<unsigned long long>(point.queries)
        );
    }
}

} // namespace

int experiment_driver(int argc, char **argv, bool allow_all_accuracies)
{
    if (argc != 9) {
        std::fprintf(
            stderr,
            "usage: %s MODE FAMILY N EPS TRIAL MATRIX_SEED ALGO_SEED DIRECT_CHECK\n"
            "  MODE: joint | adaptive; FAMILY: uniform | rademacher | planted\n"
            "  DIRECT_CHECK: 0 | 1; tau=0 means no crossing before the cap.\n",
            argv[0]);
        return 2;
    }

    try {
        const std::string mode = argv[1];
        const std::string family_name = argv[2];
        if (mode != "joint" && mode != "adaptive")
            throw std::invalid_argument("mode must be joint or adaptive");
        InstanceFamily family;
        if (!parse_instance_family(family_name, &family))
            throw std::invalid_argument("unknown instance family");
        const int n = parse_integer(argv[3]);
        const int trial = parse_integer(argv[5]);
        const int direct_check = parse_integer(argv[8]);
        if (n <= 0 || trial < 0 || (direct_check != 0 && direct_check != 1))
            throw std::invalid_argument("invalid dimension, trial, or direct-check flag");
        const auto matrix_seed = parse_seed(argv[6]);
        const auto algorithm_seed = parse_seed(argv[7]);

        const bool all = std::string(argv[4]) == "all";
        if (all && !allow_all_accuracies)
            throw std::invalid_argument("EPS=all is supported by augmented_large");
        const std::vector<double> accuracies = all
            ? std::vector<double>{0.4, 0.3, 0.2, 0.1}
            : std::vector<double>{parse_accuracy(argv[4])};

        const auto start = Clock::now();
        Matrix matrix = make_instance(family, n, n, matrix_seed, 0.25, nullptr, nullptr);
        const auto ready = Clock::now();

        for (std::size_t index = 0; index < accuracies.size(); ++index) {
            const double eps = accuracies[index];
            // Same seed schedule as the recorded seminar runs.
            const auto run_seed = algorithm_seed + index * 1000000007ull;
            const auto horizon10 = iterations(eps, 0.1, n, n);
            const auto horizon05 = iterations(eps, 0.05, n, n);
            if (horizon05 > std::numeric_limits<long long>::max() / 100)
                throw std::overflow_error("computational cap is too large");
            Options options;
            options.track_gap = true;
            options.adaptive = mode == "adaptive";
            options.direct_checks = direct_check != 0;
            options.cap = 100 * horizon05;
            if (!options.adaptive)
                options.evaluation_times = {horizon10};

            matrix.reset_counters();
            Rng rng(run_seed);
            const auto algorithm_start = Clock::now();
            const Result result = run(&matrix, eps, 0.05, &rng, options);
            const auto finished = Clock::now();
            verify_result(matrix, result, eps);
            write_result(
                mode,
                family_name,
                n,
                eps,
                trial,
                matrix_seed,
                run_seed,
                horizon10,
                horizon05,
                options,
                matrix,
                result,
                seconds(start, ready),
                seconds(algorithm_start, finished)
            );
        }
        return 0;
    } catch (const std::exception &error) {
        std::fprintf(stderr, "experiment: %s\n", error.what());
        return 2;
    }
}
