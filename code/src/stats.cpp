#include "stats.hpp"

#include <cmath>

double sample_mean(const std::vector<double> &values)
{
    if (values.empty())
        return 0.0;

    double total = 0.0;
    for (std::size_t i = 0; i < values.size(); i++)
        total += values[i];

    return total / (double)values.size();
}

// low/high are the interval endpoints of the confidence interval on the true
// success probability, given the observed successes/trials.
//
void wilson_interval(
    long long successes,
    long long trials,
    double z,
    double *low,
    double *high)
{
    if (trials <= 0) {
        *low = 0.0;
        *high = 0.0;
        return;
    }

    const double n = static_cast<double>(trials);
    const double p = successes / n;
    const double z2 = z * z;

    const double denominator = 1.0 + z2 / n;
    const double center = (p + z2 / (2.0 * n)) / denominator;
    const double spread =
        z * std::sqrt(p * (1.0 - p) / n + z2 / (4.0 * n * n)) / denominator;

    *low = center - spread;
    *high = center + spread;

    if (*low < 0.0)
        *low = 0.0;
    if (*high > 1.0)
        *high = 1.0;
}
