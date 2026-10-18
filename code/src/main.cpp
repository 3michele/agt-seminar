#include "algorithm.hpp"
#include "config.hpp"
#include "instances.hpp"
#include "record.hpp"
#include "stats.hpp"
#include "validation.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <vector>

namespace
{

double seconds_since(const std::chrono::steady_clock::time_point &start)
{
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    return elapsed.count();
}

// Distinct seeds per trial, derived from the base seeds so that the whole
// grid is reproducible from the two numbers in the config.
//
std::uint64_t derive_seed(std::uint64_t base, int trial, std::uint64_t salt)
{
    return base + (std::uint64_t)trial * 1000003ull + salt * 65537ull;
}

// Fill the fields shared by every record of a run.
//
RunRecord make_base_record(
    const Config &config,
    const char *experiment,
    std::uint64_t matrix_seed,
    std::uint64_t algo_seed,
    int trial,
    int rows,
    int cols,
    double eps,
    double rho,
    const Result &result)
{
    RunRecord record;
    record.experiment = experiment;
    record.family = config.family_name;
    record.matrix_seed = matrix_seed;
    record.algo_seed = algo_seed;
    record.trial = trial;
    record.rows = rows;
    record.cols = cols;
    record.eps = eps;
    record.rho = rho;
    record.eta = result.eta;
    record.iterations = result.iterations;
    return record;
}

// E1. Correctness and finite-time guarantee.
//
void run_e1(const Config &config, std::FILE *out, std::FILE *traj)
{
    for (std::size_t e = 0; e < config.eps_values.size(); e++) {
        const double eps = config.eps_values[e];

        for (std::size_t r = 0; r < config.rho_values.size(); r++) {
            const double rho = config.rho_values[r];

            long long successes = 0;
            std::vector<double> gap_samples;

            for (int trial = 0; trial < config.trials; trial++) {
                // Vary the salt with both parameter indices. The large rho
                // offset keeps its blocks separate from the epsilon offsets.
                //
                const std::uint64_t salt_offset = 7 * e + 10000000ull * r;
                const std::uint64_t matrix_seed = derive_seed(
                    config.matrix_seed, trial, 1 + salt_offset
                );
                const std::uint64_t algo_seed = derive_seed(
                    config.algo_seed, trial, 2 + salt_offset
                );

                Matrix payoff = make_instance(
                    config.family,
                    config.rows,
                    config.cols,
                    matrix_seed,
                    config.planted_value,
                    nullptr,
                    nullptr
                );
                payoff.reset_counters();

                Rng rng(algo_seed);

                Options options;
                options.trajectory_points = (traj != nullptr) ? config.trajectory_points : 0;

                const auto start = std::chrono::steady_clock::now();
                const Result result = run(&payoff, eps, rho, &rng, options);
                const double runtime = seconds_since(start);

                const GapReport report = compute_gap(&payoff, result.x_bar, result.y_bar);

                RunRecord record = make_base_record(
                    config,
                    "e1",
                    matrix_seed,
                    algo_seed,
                    trial,
                    config.rows,
                    config.cols,
                    eps,
                    rho,
                    result
                );
                record.runtime_seconds = runtime;
                record.has_gap = true;
                record.upper = report.upper;
                record.lower = report.lower;
                record.payoff = report.payoff;
                record.gap = report.gap;
                record.identity_residual = report.identity_residual;

                // Probabilistic certificate.
                //
                const bool satisfied = (report.gap <= eps + config.tolerance);
                record.certificate_satisfied = satisfied;
                if (satisfied)
                    successes++;

                gap_samples.push_back(report.gap);

                // Compute checkpoint gaps after the run in measurement mode,
                // so their Theta(mn) cost never touches algo_queries.
                //
                if (traj != nullptr) {
                    for (std::size_t c = 0; c < result.checkpoints.size(); c++) {
                        const CheckpointState &state = result.checkpoints[c];
                        const GapReport point = compute_gap(&payoff, state.x_bar, state.y_bar);
                        write_trajectory_row(
                            traj,
                            "e1",
                            trial,
                            eps,
                            rho,
                            config.rows,
                            config.cols,
                            state.iteration,
                            point.gap
                        );
                    }
                }

                record.algo_queries = payoff.algo_queries();
                record.measurement_queries = payoff.measurement_queries();
                write_record(out, record);
            }

            double low = 0.0;
            double high = 0.0;
            wilson_interval(successes, config.trials, 1.959964, &low, &high);

            std::printf("e1 eps=%.4g rho=%.4g m=%d n=%d: success %lld/%d, "
                        "Wilson 95%% [%.4f, %.4f], target %.4f, mean gap %.5g\n",
                        eps, rho, config.rows, config.cols,
                        successes, config.trials, low, high, 1.0 - rho,
                        sample_mean(gap_samples));
        }
    }
}

// E2. Entry-query scaling.
//
void run_e2_configuration(
    const Config &config,
    std::FILE *out,
    int rows,
    int cols,
    double eps,
    double rho,
    std::uint64_t salt_offset)
{
    const long long expected_iterations = iterations(eps, rho, rows, cols);
    const std::uint64_t expected_queries =
        (std::uint64_t)expected_iterations * ((std::uint64_t)rows + cols);

    for (int trial = 0; trial < config.trials; trial++) {
        const std::uint64_t matrix_seed = derive_seed(
            config.matrix_seed, trial, 1 + salt_offset
        );
        const std::uint64_t algo_seed = derive_seed(
            config.algo_seed, trial, 2 + salt_offset
        );

        Matrix payoff = make_instance(
            config.family,
            rows,
            cols,
            matrix_seed,
            config.planted_value,
            nullptr,
            nullptr
        );
        payoff.reset_counters();

        Rng rng(algo_seed);
        Options options;

        const auto start = std::chrono::steady_clock::now();
        const Result result = run(&payoff, eps, rho, &rng, options);
        const double runtime = seconds_since(start);

        // Q = T(m+n) is exact. A mismatch indicates a broken update or counter.
        if (payoff.algo_queries() != expected_queries) {
            std::fprintf(stderr,
                         "e2: measured %llu queries, expected exactly %llu "
                         "(rows=%d, cols=%d, eps=%.17g, rho=%.17g)\n",
                         (unsigned long long)payoff.algo_queries(),
                         (unsigned long long)expected_queries,
                         rows, cols, eps, rho);
            std::abort();
        }

        RunRecord record = make_base_record(
            config,
            "e2",
            matrix_seed,
            algo_seed,
            trial,
            rows,
            cols,
            eps,
            rho,
            result
        );
        record.runtime_seconds = runtime;
        record.algo_queries = payoff.algo_queries();
        record.measurement_queries = payoff.measurement_queries();

        write_record(out, record);
    }

    const double area = (double)rows * (double)cols;
    std::printf("e2 m=%d n=%d eps=%.4g rho=%.4g: queries %llu (exact match), "
                "ratio to mn %.6g\n",
                rows, cols, eps, rho,
                (unsigned long long)expected_queries,
                (double)expected_queries / area);
}

// E2. Entry-query scaling (real entry-point).
//
// Three nested sweeps:
//   1. rho (outermost, offset by a large multiplier so it can never collide with the terms below it)
//   2. the square dimension list (--dims)
// --dims and --rect-dims append to the same dimension list, crossed with eps.
//
void run_e2(const Config &config, std::FILE *out)
{
    if (config.dimensions.empty()) {
        std::fprintf(stderr, "e2: --dims is required\n");
        std::exit(1);
    }

    for (std::size_t r = 0; r < config.rho_values.size(); r++) {
        const double rho = config.rho_values[r];
        const std::uint64_t rho_offset = 100000000ull * r;

        for (std::size_t d = 0; d < config.dimensions.size(); d++) {
            const int rows = config.dimensions[d].first;
            const int cols = config.dimensions[d].second;

            for (std::size_t e = 0; e < config.eps_values.size(); e++)
                run_e2_configuration(
                    config,
                    out,
                    rows,
                    cols,
                    config.eps_values[e],
                    rho,
                    rho_offset + 7 * d
                );
        }
    }
}

// Matrix dump.
//
// We generate the matrix, with the specified seeds, and print it to stdout.
//
void run_dump(const Config &config, std::FILE *out)
{
    Matrix payoff = make_instance(
        config.family,
        config.rows,
        config.cols,
        config.matrix_seed,
        config.planted_value,
        nullptr,
        nullptr
    );

    // Machine-readable, full-precision input for the independent LP gate.
    // Labels and rounded display values would change the reconstructed matrix.
    std::fprintf(out, "%d %d\n", config.rows, config.cols);
    for (int i = 0; i < config.rows; ++i) {
        for (int j = 0; j < config.cols; ++j)
            std::fprintf(out, "%s%.17g", j == 0 ? "" : " ", payoff.raw(i, j));
        std::fputc('\n', out);
    }
}

} // namespace

int main(int argc, char **argv) try
{
    Config config;

    if (argc <= 1) {
        print_usage();
        return 1;
    }

    if (!parse_config(argc, argv, &config))
        return 1;

    if (config.experiment == "dump") {
        std::FILE *dump_target = stdout;
        run_dump(config, dump_target);
        return 0;
    }

    std::FILE *out = std::fopen(config.out_path.c_str(), "w");
    if (out == nullptr) {
        std::fprintf(stderr, "main: cannot open %s\n", config.out_path.c_str());
        return 1;
    }
    write_record_header(out);

    std::FILE *traj = nullptr;
    if (!config.trajectory_path.empty()) {
        traj = std::fopen(config.trajectory_path.c_str(), "w");
        if (traj == nullptr) {
            std::fprintf(stderr, "main: cannot open %s\n", config.trajectory_path.c_str());
            std::fclose(out);
            return 1;
        }
        write_trajectory_header(traj);
    }

    if (config.experiment == "e1")
        run_e1(config, out, traj);
    else if (config.experiment == "e2")
        run_e2(config, out);
    else {
        std::fprintf(stderr, "main: unknown experiment %s\n", config.experiment.c_str());
        std::fclose(out);
        if (traj != nullptr)
            std::fclose(traj);
        return 1;
    }

    std::fclose(out);

    if (traj != nullptr)
        std::fclose(traj);

    return 0;
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "main: %s\n", error.what());
    return 1;
}
