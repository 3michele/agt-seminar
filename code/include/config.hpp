// Command line parsing.
//
#ifndef AGT_CONFIG_HPP
#define AGT_CONFIG_HPP

#include "instances.hpp"

#include <cstdint>
#include <string>
#include <vector>

struct Config
{
    // Type of experiment: E1 or E2.
    std::string experiment;

    InstanceFamily family;
    std::string family_name;

    int rows;
    int cols;
    // E2 configurations: square or rectangular (rows, cols) pairs.
    std::vector<std::pair<int, int>> dimensions;

    std::vector<double> eps_values;
    std::vector<double> rho_values;

    int trials;

    std::uint64_t matrix_seed;
    std::uint64_t algo_seed;

    double planted_value;

    int trajectory_points; // checkpoints to log per run, 0 disables
    double tolerance;      // numerical slack in the certificate check

    std::string out_path;
    std::string trajectory_path; // required iff trajectory_points > 0

    Config();
};

// Returns false and prints a diagnostic message on a malformed command line.
//
bool parse_config(int argc, char **argv, Config *config);

void print_usage();

#endif
