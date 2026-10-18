#include "config.hpp"
#include "algorithm.hpp"

#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <stdexcept>

template <typename Integer>
static Integer parse_integer(const char *text)
{
    Integer value{};
    const char *end = text + std::strlen(text);
    const auto parsed = std::from_chars(text, end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        throw std::invalid_argument("expected an integer in range");
    return value;
}

static double parse_double(const char *text)
{
    char *end = nullptr;
    errno = 0;
    const double value = std::strtod(text, &end);
    if (end == text || *end != '\0' || errno == ERANGE || !std::isfinite(value))
        throw std::invalid_argument("expected a finite number in range");
    return value;
}

Config::Config() :
    experiment(),
    family(InstanceFamily::UNIFORM),
    family_name("uniform"),
    rows(64),
    cols(64),
    dimensions(),
    eps_values(),
    rho_values(),
    trials(100),
    matrix_seed(1),
    algo_seed(1),
    planted_value(0.25),
    trajectory_points(0),
    tolerance(1e-9),
    out_path("results/runs.csv"),
    trajectory_path()
{
}

// "N" -> (N,N);  "RxC" -> (R,C).
//
static bool parse_dims_list(const char *text, std::vector<std::pair<int, int>> *out)
{
    out->clear();

    const char *cursor = text;
    while (*cursor != '\0') {
        char *end = nullptr;
        const long rows = std::strtol(cursor, &end, 10);

        if (end == cursor) {
            return false; // No leading integer.
        }

        long cols = rows;
        if (*end == 'x') {
            char *end_cols = nullptr;
            cols = std::strtol(end + 1, &end_cols, 10);
            if (end_cols == end + 1) {
                return false; // No column count after 'x'.
            }
            end = end_cols;
        }

        if (rows <= 0 || cols <= 0 ||
            rows > std::numeric_limits<int>::max() ||
            cols > std::numeric_limits<int>::max()) {
            return false;
        }

        out->push_back(std::make_pair((int)rows, (int)cols));
        cursor = end;

        if (*cursor == ',' && cursor[1] != '\0')
            cursor++;
        else if (*cursor != '\0')
            return false;
    }

    return !out->empty();
}

static bool parse_double_list(const char *text, std::vector<double> *out)
{
    out->clear();

    const char *cursor = text;
    while (*cursor != '\0') {
        char *end = nullptr;
        const double value = std::strtod(cursor, &end);

        if (end == cursor || !std::isfinite(value))
            return false;

        out->push_back(value);
        cursor = end;

        if (*cursor == ',' && cursor[1] != '\0')
            cursor++;
        else if (*cursor != '\0')
            return false;
    }

    return !out->empty();
}

void print_usage()
{
    std::printf(
        "usage: main --experiment NAME [options]\n"
        "\n"
        "experiments\n"
        "  e1            correctness and finite-time guarantee\n"
        "  e2            entry-query scaling sweep over square dimensions\n"
        "  dump          write one instance in plain text, for the LP gate\n"
        "\n"
        "options\n"
        "  --family NAME        uniform | rademacher | planted\n"
        "  --m INT              rows (default 64)\n"
        "  --n INT              columns (default 64)\n"
        "  --dims LIST          comma separated N or RxC dimensions, e2 only\n"
        "  --rect-dims LIST     comma separated RxC pairs, e.g. 32x128,128x32,\n"
        "                       e2 only; independent of --dims, both may be given\n"
        "  --eps LIST           comma separated accuracies, e.g. 0.4,0.3\n"
        "  --delta LIST         comma separated failure probabilities, e.g. 0.1,0.05\n"
        "  --rho LIST           compatibility alias for --delta\n"
        "  --trials INT         independent trials per configuration (default 100)\n"
        "  --matrix-seed U64    base seed for instance generation (default 1)\n"
        "  --algo-seed U64      base seed for the algorithm RNG (default 1)\n"
        "  --planted-value F    saddle value for the planted family (default 0.25)\n"
        "  --checkpoints INT    trajectory points per run, 0 disables (default 0)\n"
        "  --tolerance FLOAT    numerical slack in the certificate check (1e-9)\n"
        "  --out PATH           run CSV (default results/runs.csv)\n"
        "  --traj-out PATH      trajectory CSV, required when --checkpoints > 0\n"
        "  --help               this message\n"
    );
}

bool parse_config(int argc, char **argv, Config *config) try
{
    for (int i = 1; i < argc; i++) {
        const char *flag = argv[i];

        if (std::strcmp(flag, "--help") == 0) {
            print_usage();
            std::exit(0);
        }

        if (i + 1 >= argc) {
            std::fprintf(stderr, "config: missing value for %s\n", flag);
            return false;
        }

        const char *value = argv[++i];

        if (std::strcmp(flag, "--experiment") == 0) {
            config->experiment = value;
        }
        else if (std::strcmp(flag, "--family") == 0) {
            if (!parse_instance_family(value, &config->family)) {
                std::fprintf(stderr, "config: unknown family %s\n", value);
                return false;
            }
            config->family_name = value;
        }
        else if (std::strcmp(flag, "--m") == 0) {
            config->rows = parse_integer<int>(value);
        }
        else if (std::strcmp(flag, "--n") == 0) {
            config->cols = parse_integer<int>(value);
        }
        else if (std::strcmp(flag, "--dims") == 0 ||
                 std::strcmp(flag, "--rect-dims") == 0) {
            std::vector<std::pair<int, int>> dimensions;
            if (!parse_dims_list(value, &dimensions)) {
                std::fprintf(
                    stderr,
                    "config: malformed dims list %s (expected N or RxC, comma separated)\n",
                    value
                );
                return false;
            }
            config->dimensions.insert(config->dimensions.end(), dimensions.begin(), dimensions.end());
        }
        else if (std::strcmp(flag, "--eps") == 0) {
            if (!parse_double_list(value, &config->eps_values)) {
                std::fprintf(stderr, "config: malformed epsilon list %s\n", value);
                return false;
            }
        }
        else if (std::strcmp(flag, "--delta") == 0 || std::strcmp(flag, "--rho") == 0) {
            if (!parse_double_list(value, &config->rho_values)) {
                std::fprintf(stderr, "config: malformed rho list %s\n", value);
                return false;
            }
        }
        else if (std::strcmp(flag, "--trials") == 0) {
            config->trials = parse_integer<int>(value);
        }
        else if (std::strcmp(flag, "--matrix-seed") == 0) {
            config->matrix_seed = parse_integer<std::uint64_t>(value);
        }
        else if (std::strcmp(flag, "--algo-seed") == 0) {
            config->algo_seed = parse_integer<std::uint64_t>(value);
        }
        else if (std::strcmp(flag, "--planted-value") == 0) {
            config->planted_value = parse_double(value);
        }
        else if (std::strcmp(flag, "--checkpoints") == 0) {
            config->trajectory_points = parse_integer<int>(value);
        }
        else if (std::strcmp(flag, "--tolerance") == 0) {
            config->tolerance = parse_double(value);
        }
        else if (std::strcmp(flag, "--out") == 0) {
            config->out_path = value;
        }
        else if (std::strcmp(flag, "--traj-out") == 0) {
            config->trajectory_path = value;
        }
        else {
            std::fprintf(stderr, "config: unknown flag %s\n", flag);
            return false;
        }
    }

    if (config->experiment.empty()) {
        std::fprintf(stderr, "config: --experiment is required\n");
        return false;
    }

    if (config->eps_values.empty())
        config->eps_values.push_back(0.3);

    if (config->rho_values.empty())
        config->rho_values.push_back(0.1);

    if (config->experiment != "e1" && config->experiment != "e2" &&
        config->experiment != "dump")
        throw std::invalid_argument("experiment must be e1, e2 or dump");
    if (config->rows <= 0 || config->cols <= 0 || config->trials <= 0 ||
        config->trajectory_points < 0 || config->tolerance < 0 ||
        config->planted_value <= -1 || config->planted_value >= 1)
        throw std::invalid_argument("invalid dimensions, trials, checkpoints, tolerance or planted value");
    if (config->experiment == "e2" && config->dimensions.empty())
        throw std::invalid_argument("e2 requires --dims or --rect-dims");
    if (config->experiment != "e2" && !config->dimensions.empty())
        throw std::invalid_argument("dimension lists are only supported by e2");
    if (!config->trajectory_path.empty() && config->trajectory_path == config->out_path)
        throw std::invalid_argument("--out and --traj-out must be different files");
    for (double eps : config->eps_values) {
        for (double rho : config->rho_values) {
            iterations(eps, rho, config->rows, config->cols);
            for (const auto &[rows, cols] : config->dimensions)
                iterations(eps, rho, rows, cols);
        }
    }

    if (config->trajectory_points > 0 && config->trajectory_path.empty()) {
        std::fprintf(stderr, "config: --checkpoints requires --traj-out\n");
        return false;
    }

    return true;
}
catch (const std::exception &error)
{
    std::fprintf(stderr, "config: %s\n", error.what());
    return false;
}
