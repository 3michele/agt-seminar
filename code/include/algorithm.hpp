// Fixed-horizon and gap-stopping multiplicative weights.
//
// The algorithm runs for
//
//     T = ceil(16 * eps^-2 * ln(mn/rho))
//
// iterations with the constant step eta = eps/4 and returns the empirical
// distributions. Options can also record the first satisfactory gap, continue
// to fixed observation times, or stop immediately at that first crossing.
// The parameter named rho in the original C++ interface is delta in the report.
//
// The score vectors are maintained incrementally:
//
//     U = A Y     changes by eta * column_{j_t}(A)   when Y gains eta*e_{j_t},
//     V = -A^T X  changes by -eta * row_{i_t}(A)     when X gains eta*e_{i_t},
//
#ifndef AGT_ALGORITHM_HPP
#define AGT_ALGORITHM_HPP

#include "matrix.hpp"
#include "rng.hpp"

#include <vector>

// Iteration count T = ceil(16*eps^-2*ln(mn/rho)).
//
long long iterations(double eps, double rho, int rows, int cols);

struct Options
{
    int trajectory_points;
    bool track_gap = false;      // Scan U,V each round; no extra matrix queries.
    bool adaptive = false;       // Stop at the first gap <= eps; needs track_gap.
    bool direct_checks = false;  // Cross-check selected gaps by a full matrix scan.
    long long cap = 0;           // Maximum executed rounds; 0 selects the horizon.

    // Extra gap observations when track_gap is enabled. These do not extend a run.
    std::vector<long long> evaluation_times;

    Options() : trajectory_points(0)
    {
    }
};

struct GapPoint
{
    long long iteration;
    double gap;
    std::uint64_t queries;
};

// Legacy strategy checkpoints can be independently validated by a full scan.
// GapPoint uses the maintained scores and needs no additional entry queries.
//
struct CheckpointState
{
    long long iteration; // t.
    std::vector<double> x_bar;
    std::vector<double> y_bar;
};

struct Result
{
    long long iterations; // Rounds actually executed, including when stopped early.
    double eta;
    std::vector<double> x_bar;
    std::vector<double> y_bar;
    std::vector<CheckpointState> checkpoints;
    std::vector<GapPoint> gap_points;
    long long first_crossing = 0; // 0 means not observed by the end of the run.
    double first_gap = -1;     // -1 if no crossing was observed.
    double preceding_gap = -1; // -1 if no crossing or no previous iterate exists.
    double final_gap = -1;     // -1 if gap tracking was disabled.
    double direct_check_error = 0;
    std::uint64_t first_queries = 0;
};

// Run on a finalized matrix. Reset its counters before each independent run;
// run() accumulates reads in the existing counters. Returned strategies are
// empirical action frequencies over the rounds actually executed.
//
Result run(
    const Matrix *payoff,
    double eps,
    double rho,
    Rng *rng,
    const Options &options
);

#endif
