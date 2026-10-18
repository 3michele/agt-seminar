// crosscheck.cpp — development-time correctness tests.
//
// This binary is not an experiment: it produces no measurement and nothing
// here appears in the report. It exists so that the subtle parts of the
// implementation fail loudly during development rather than silently during
// a sweep.
//
// Tests
//   1. incremental against naive maintenance of Version B's score vectors;
//   2. the query counters charge the declared amounts to the right counter;
//   3. the planted saddle point has the value it was built with;
//   4. the Gibbs sampler survives scores that would overflow exp();
//   5. gap equals the sum of the two regrets.

#include "gibbs.hpp"
#include "instances.hpp"
#include "matrix.hpp"
#include "validation.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace
{

int failures = 0;

void check(bool condition, const char *what)
{
    if (condition) {
        std::printf("  ok   %s\n", what);
    } else {
        std::printf("  FAIL %s\n", what);
        failures++;
    }
}

// Test 1. Version B maintains U = A Y and V = -A^T X incrementally. Replaying
// a fixed index sequence against a direct evaluation must give the same
// vectors at every step.
//
void test_incremental_updates()
{
    std::printf("incremental score updates\n");

    const int m = 7;
    const int n = 5;
    const double eta = 0.05;

    Matrix payoff = make_instance(InstanceFamily::UNIFORM, m, n, 42, 0.0, nullptr, nullptr);

    const int rows_played[] = {0, 3, 3, 6, 1, 0, 4, 2};
    const int cols_played[] = {2, 2, 0, 4, 1, 3, 3, 0};
    const int steps = 8;

    std::vector<double> x((std::size_t)m, 0.0);
    std::vector<double> y((std::size_t)n, 0.0);
    std::vector<double> u((std::size_t)m, 0.0);
    std::vector<double> v((std::size_t)n, 0.0);
    std::vector<double> column((std::size_t)m, 0.0);
    std::vector<double> row((std::size_t)n, 0.0);

    double worst = 0.0;

    for (int t = 0; t < steps; t++) {
        const int i = rows_played[t];
        const int j = cols_played[t];

        x[(std::size_t)i] += eta;
        y[(std::size_t)j] += eta;

        payoff.read_column(j, column.data());
        for (int r = 0; r < m; r++)
            u[(std::size_t)r] += eta * column[(std::size_t)r];

        payoff.read_row(i, row.data());
        for (int c = 0; c < n; c++)
            v[(std::size_t)c] -= eta * row[(std::size_t)c];

        // Naive recomputation from scratch.
        for (int r = 0; r < m; r++) {
            double total = 0.0;
            for (int c = 0; c < n; c++)
                total += payoff.raw(r, c) * y[(std::size_t)c];

            const double difference = std::fabs(total - u[(std::size_t)r]);
            if (difference > worst)
                worst = difference;
        }

        for (int c = 0; c < n; c++) {
            double total = 0.0;
            for (int r = 0; r < m; r++)
                total += payoff.raw(r, c) * x[(std::size_t)r];

            const double difference = std::fabs(-total - v[(std::size_t)c]);
            if (difference > worst)
                worst = difference;
        }
    }

    std::printf("  largest deviation %.3g\n", worst);
    check(worst < 1e-12, "incremental U and V match direct evaluation");
}

// Test 2. The counters must charge exactly the declared amounts, to the
// counter selected by the current mode.
void test_query_counters()
{
    std::printf("query counters\n");

    const int m = 6;
    const int n = 4;

    Matrix payoff = make_instance(InstanceFamily::UNIFORM, m, n, 3, 0.0, nullptr, nullptr);
    std::vector<double> row_buffer((std::size_t)n, 0.0);
    std::vector<double> column_buffer((std::size_t)m, 0.0);

    payoff.reset_counters();
    payoff.set_count_mode(CountMode::ALGORITHM);
    payoff.read_row(0, row_buffer.data());
    check(payoff.algo_queries() == (std::uint64_t)n, "read_row charges n to algo");

    payoff.read_column(0, column_buffer.data());
    check(payoff.algo_queries() == (std::uint64_t)(n + m), "read_column adds m to algo");
    check(payoff.measurement_queries() == 0, "measurement counter untouched so far");

    payoff.set_count_mode(CountMode::MEASUREMENT);
    payoff.read_row(1, row_buffer.data());
    check(
        payoff.measurement_queries() == (std::uint64_t)n,
        "measurement mode charges the other counter"
    );
    check(
        payoff.algo_queries() == (std::uint64_t)(n + m),
        "algo counter frozen in measurement mode"
    );

    payoff.set_count_mode(CountMode::ALGORITHM);
    payoff.reset_counters();
    check(payoff.algo_queries() == 0 && payoff.measurement_queries() == 0,
          "reset clears both counters");
}

// Test 3. The planted construction must place the saddle where it says.
void test_planted_instance()
{
    std::printf("planted saddle point\n");

    const int m = 11;
    const int n = 9;
    const double value = 0.25;

    int star_row = -1;
    int star_col = -1;
    Matrix payoff = make_instance(InstanceFamily::PLANTED, m, n, 5, value, &star_row, &star_col);

    check(std::fabs(payoff.raw(star_row, star_col) - value) < 1e-15,
          "the saddle entry equals the planted value");

    bool row_ok = true;
    for (int j = 0; j < n; j++) {
        if (payoff.raw(star_row, j) < value - 1e-15)
            row_ok = false;
    }
    check(row_ok, "row i* is bounded below by the planted value");

    bool col_ok = true;
    for (int i = 0; i < m; i++) {
        if (payoff.raw(i, star_col) > value + 1e-15)
            col_ok = false;
    }
    check(col_ok, "column j* is bounded above by the planted value");

    // The pure pair must have zero gap, so it is an exact equilibrium.
    std::vector<double> x((std::size_t)m, 0.0);
    std::vector<double> y((std::size_t)n, 0.0);
    x[(std::size_t)star_row] = 1.0;
    y[(std::size_t)star_col] = 1.0;

    const GapReport report = compute_gap(&payoff, x, y);
    check(std::fabs(report.gap) < 1e-14, "the planted pair has zero duality gap");
    check(std::fabs(report.payoff - value) < 1e-14, "the game value equals the planted value");
}

// Test 4. The sampler must survive scores that would overflow a naive
// exponential, which is exactly the situation the shift exists to handle.
void test_gibbs_stability()
{
    std::printf("Gibbs sampler stability\n");

    const int n = 16;
    std::vector<double> scores((std::size_t)n, 0.0);

    // Spread far beyond the range where exp() is finite.
    for (int i = 0; i < n; i++)
        scores[(std::size_t)i] = -5000.0 * (double)i;

    Rng rng(99);
    GibbsSampler sampler(n);

    bool all_valid = true;
    bool always_largest = true;

    for (int t = 0; t < 200; t++) {
        const int index = sampler.sample(scores.data(), 1.0, &rng);
        if (index < 0 || index >= n)
            all_valid = false;
        if (index != 0)
            always_largest = false;
    }

    check(all_valid, "sampler returns a valid index under extreme scores");
    check(always_largest, "sampler concentrates on the unique maximiser");

    // With equal scores the sampler must spread over every coordinate.
    for (int i = 0; i < n; i++)
        scores[(std::size_t)i] = 3.0;

    std::vector<int> hits((std::size_t)n, 0);
    for (int t = 0; t < 4000; t++)
        hits[(std::size_t)sampler.sample(scores.data(), 1.0, &rng)]++;

    bool covered = true;
    for (int i = 0; i < n; i++) {
        if (hits[(std::size_t)i] == 0)
            covered = false;
    }
    check(covered, "sampler is uniform when all scores agree");
}

// Test 5. gap = Alice regret + Bob regret.
void test_gap_identity()
{
    std::printf("gap identity\n");

    const int m = 6;
    const int n = 8;

    Matrix payoff = make_instance(InstanceFamily::UNIFORM, m, n, 13, 0.0, nullptr, nullptr);

    std::vector<double> x((std::size_t)m, 1.0 / (double)m);
    std::vector<double> y((std::size_t)n, 1.0 / (double)n);

    const GapReport report = compute_gap(&payoff, x, y);

    check(report.identity_residual < 1e-14, "gap equals the sum of the two regrets");
    check(report.lower <= report.payoff + 1e-14, "L(x) <= h(x,y)");
    check(report.payoff <= report.upper + 1e-14, "h(x,y) <= U(y)");
}

} // namespace

int main()
{
    std::printf("agt cross-checks (development only)\n\n");

    test_incremental_updates();
    test_query_counters();
    test_planted_instance();
    test_gibbs_stability();
    test_gap_identity();

    std::printf("\n%s\n", (failures == 0) ? "all checks passed" : "CHECKS FAILED");
    return (failures == 0) ? 0 : 1;
}
