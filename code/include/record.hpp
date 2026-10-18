// Per-run output schema.
//
// One CSV row per run.
//
#ifndef AGT_RECORD_HPP
#define AGT_RECORD_HPP

#include <cstdint>
#include <cstdio>
#include <string>

struct RunRecord
{
    std::string experiment;
    std::string family;
    std::uint64_t matrix_seed;
    std::uint64_t algo_seed;
    int trial;
    int rows;
    int cols;
    double eps;
    double rho;
    double eta;
    long long iterations;      // T, fixed in advance

    std::uint64_t algo_queries;
    std::uint64_t measurement_queries;
    double runtime_seconds;

    bool has_gap;
    double upper;
    double lower;
    double payoff;
    double gap;
    double identity_residual; // |gap - (Alice regret + Bob regret)|, ~0

    bool certificate_satisfied; // gap <= eps + tolerance; can fail at rate <= rho

    RunRecord();
};

void write_record_header(std::FILE *out);
void write_record(std::FILE *out, const RunRecord &record);

// Trajectory rows live in a separate file, one per logged checkpoint.
//
void write_trajectory_header(std::FILE *out);

void write_trajectory_row(
    std::FILE *out,
    const std::string &experiment,
    int trial,
    double eps,
    double rho,
    int m,
    int n,
    long long iteration,
    double gap
);

#endif
