#include "algorithm.hpp"

#include "gibbs.hpp"
#include "validation.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

long long iterations(double eps, double rho, int rows, int cols)
{
    if (!std::isfinite(eps) || eps <= 0.0 || eps > 1.0 ||
        !std::isfinite(rho) || rho <= 0.0 || rho >= 1.0 ||
        rows <= 0 || cols <= 0) {
        throw std::invalid_argument(
            "require 0 < eps <= 1, 0 < delta < 1, positive dimensions"
        );
    }

    const double argument = (double)rows * (double)cols / rho;
    const double count = 16.0 * std::log(argument) / (eps * eps);
    if (!std::isfinite(count) || count >= (double)std::numeric_limits<long long>::max()) {
        throw std::overflow_error("iteration count is too large");
    }

    return (long long)std::ceil(count);
}

// Geometric checkpoint schedule 1,2,4,8,... truncated to the max.
static bool should_checkpoint(long long iteration, int logged_so_far, int budget)
{
    if (budget <= 0 || logged_so_far >= budget)
        return false;

    long long threshold = 1;
    for (int i = 0; i < logged_so_far; i++)
    {
        if (threshold > std::numeric_limits<long long>::max() / 2)
            return false;
        threshold *= 2;
    }

    return iteration >= threshold;
}

Result run(
    const Matrix *payoff,
    double eps,
    double rho,
    Rng *rng,
    const Options &options)
{
    const int m = payoff->rows();
    const int n = payoff->cols();

    if (options.cap < 0 || options.trajectory_points < 0 ||
        (options.adaptive && !options.track_gap)) {
        throw std::invalid_argument(
            "invalid run options: adaptive mode requires gap tracking"
        );
    }

    Result result;
    result.eta = eps / 4.0;
    result.iterations = iterations(eps, rho, m, n);

    const double eta = result.eta;
    const long long horizon = result.iterations;
    const long long total = options.cap > 0 ? options.cap : horizon;

    std::vector<double> x((std::size_t)m, 0.0);
    std::vector<double> y((std::size_t)n, 0.0);
    std::vector<double> u((std::size_t)m, 0.0);
    std::vector<double> v((std::size_t)n, 0.0);
    std::vector<double> column((std::size_t)m, 0.0);
    std::vector<double> row((std::size_t)n, 0.0);

    GibbsSampler row_sampler(m);
    GibbsSampler column_sampler(n);

    int logged = 0;
    double previous_gap = -1;
    long long actual = 0;

    for (long long t = 1; t <= total; t++) {
        // Both draws use the same pre-update scores. X,Y already contain eta,
        // so the Gibbs coefficient is 1.
        const int row_index = row_sampler.sample(u.data(), 1.0, rng);
        const int column_index = column_sampler.sample(v.data(), 1.0, rng);

        x[(std::size_t)row_index] += eta;
        y[(std::size_t)column_index] += eta;

        payoff->read_column(column_index, column.data());
        for (int i = 0; i < m; i++)
            u[(std::size_t)i] += eta * column[(std::size_t)i];

        payoff->read_row(row_index, row.data());
        for (int j = 0; j < n; j++)
            v[(std::size_t)j] -= eta * row[(std::size_t)j];

        actual = t;
        if (options.track_gap) {
            // U=AY and V=-A^T X give the exact mathematical gap identity.
            //
            // No matrix entries are read here; only the maintained scores.
            const double gap = (
                *std::max_element(u.begin(), u.end())
                + *std::max_element(v.begin(), v.end())
            ) / (t * eta);
            result.final_gap = gap;

            const bool first = result.first_crossing == 0 && gap <= eps;
            if (first) {
                result.first_crossing = t;
                result.first_gap = gap;
                result.preceding_gap = previous_gap;
                result.first_queries = payoff->algo_queries();
            }

            const bool evaluation = t == horizon ||
                std::find(options.evaluation_times.begin(), options.evaluation_times.end(), t)
                    != options.evaluation_times.end();
            const bool geometric = (t & (t - 1)) == 0;
            if (first || evaluation || geometric || t == total) {
                result.gap_points.push_back({t, gap, payoff->algo_queries()});
            }

            if (options.direct_checks && (first || evaluation || t == total)) {
                std::vector<double> x_bar(x);
                std::vector<double> y_bar(y);
                for (double &value : x_bar)
                    value /= t * eta;
                for (double &value : y_bar)
                    value /= t * eta;
                const auto direct = compute_gap(payoff, x_bar, y_bar);
                result.direct_check_error = std::max(
                    result.direct_check_error,
                    std::fabs(direct.gap - gap)
                );
            }
            previous_gap = gap;

            // Joint mode continues after tau to preserve the E1 observation.
            // If tau is later than the horizon, continue searching to the cap.
            if (result.first_crossing > 0 && (options.adaptive || t >= horizon))
                break;
        }

        if (should_checkpoint(t, logged, options.trajectory_points)) {
            // Normalizing by the mass accumulated so far, t*eta, gives the
            // empirical strategies at this checkpoint.
            const double mass = (double)t * eta;

            CheckpointState state;
            state.iteration = t;
            state.x_bar.resize((std::size_t)m);
            state.y_bar.resize((std::size_t)n);

            for (int i = 0; i < m; i++)
                state.x_bar[(std::size_t)i] = x[(std::size_t)i] / mass;

            for (int j = 0; j < n; j++)
                state.y_bar[(std::size_t)j] = y[(std::size_t)j] / mass;

            result.checkpoints.push_back(state);
            logged++;
        }
    }

    // Normalize by the rounds actually executed (tau in adaptive mode,
    // or the fixed horizon in an ordinary E1/E2 run).
    result.iterations = actual;
    const double mass = (double)actual * eta;

    result.x_bar.resize((std::size_t)m);
    for (int i = 0; i < m; i++)
        result.x_bar[(std::size_t)i] = x[(std::size_t)i] / mass;

    result.y_bar.resize((std::size_t)n);
    for (int j = 0; j < n; j++)
        result.y_bar[(std::size_t)j] = y[(std::size_t)j] / mass;

    return result;
}
