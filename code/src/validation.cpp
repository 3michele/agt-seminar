#include "validation.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

GapReport compute_gap(
    const Matrix *payoff,
    const std::vector<double> &x,
    const std::vector<double> &y)
{
    const int m = payoff->rows();
    const int n = payoff->cols();

    payoff->set_count_mode(CountMode::MEASUREMENT);

    std::vector<double> row((std::size_t)n, 0.0);
    std::vector<double> ay((std::size_t)m, 0.0);

    // One pass over the rows gives both Ay and, accumulated against x, the
    // vector A^T x.
    //
    std::vector<double> atx((std::size_t)n, 0.0);
    for (int i = 0; i < m; i++) {
        payoff->read_row(i, row.data());

        double product = 0.0;
        for (int j = 0; j < n; j++)
            product += row[(std::size_t)j] * y[(std::size_t)j];
        ay[(std::size_t)i] = product;

        const double weight = x[(std::size_t)i];
        for (int j = 0; j < n; j++)
            atx[(std::size_t)j] += weight * row[(std::size_t)j];
    }

    double upper = ay[0];
    for (int i = 1; i < m; i++) {
        if (ay[(std::size_t)i] > upper)
            upper = ay[(std::size_t)i];
    }

    double lower = atx[0];
    for (int j = 1; j < n; j++) {
        if (atx[(std::size_t)j] < lower)
            lower = atx[(std::size_t)j];
    }

    double payoff_value = 0.0;
    for (int i = 0; i < m; i++)
        payoff_value += x[(std::size_t)i] * ay[(std::size_t)i];

    GapReport report;
    report.upper = upper;
    report.lower = lower;
    report.payoff = payoff_value;
    report.gap = upper - lower;
    report.alice_regret = upper - payoff_value;
    report.bob_regret = payoff_value - lower;
    report.identity_residual = std::fabs(
        report.gap - (report.alice_regret + report.bob_regret)
    );

    payoff->set_count_mode(CountMode::ALGORITHM);

    return report;
}
