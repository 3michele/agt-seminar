// Summary statistics for the output.
//
#ifndef AGT_STATS_HPP
#define AGT_STATS_HPP

#include <vector>

double sample_mean(const std::vector<double> &values);

// Wilson score interval for a binomial proportion.
//
// Compare the observed success rate for gap <= eps with the target 1 - rho.
//
void wilson_interval(
    long long successes,
    long long trials,
    double z,
    double *low,
    double *high
);

#endif
