#include "algorithm.hpp"
#include "gibbs.hpp"
#include "instances.hpp"
#include "validation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

int main()
{
    double worst_gap_error = 0.0;
    for (auto family : {
        InstanceFamily::UNIFORM,
        InstanceFamily::RADEMACHER,
        InstanceFamily::PLANTED
    }) {
        Matrix payoff = make_instance(family, 7, 5, 834, 0.0, nullptr, nullptr);
        const double eps = 0.3;
        const double eta = eps / 4;
        const long long horizon = iterations(eps, 0.05, 7, 5);

        Options options;
        options.track_gap = true;
        options.direct_checks = true;
        options.cap = 100 * horizon;
        options.evaluation_times = {iterations(eps, 0.1, 7, 5)};

        Rng rng(981);
        payoff.reset_counters();
        const auto result = run(&payoff, eps, 0.05, &rng, options);
        if (payoff.algo_queries() != 12ull * horizon)
            throw std::runtime_error("fixed count");

        // Replay the same draws and recompute the full gap every round. This
        // checks the first crossing independently of the logged checkpoints.
        Rng replay_rng(981);
        GibbsSampler row_sampler(7);
        GibbsSampler column_sampler(5);
        std::vector<double> x(7);
        std::vector<double> y(5);
        std::vector<double> row_scores(7);
        std::vector<double> column_scores(5);
        std::vector<double> row(5);
        std::vector<double> column(7);
        long long first_crossing = 0;

        for (long long t = 1; t <= horizon; t++) {
            const int i = row_sampler.sample(row_scores.data(), 1, &replay_rng);
            const int j = column_sampler.sample(column_scores.data(), 1, &replay_rng);
            x[i] += eta;
            y[j] += eta;
            payoff.read_column(j, column.data());
            payoff.read_row(i, row.data());
            for (int k = 0; k < 7; k++)
                row_scores[k] += eta * column[k];
            for (int k = 0; k < 5; k++)
                column_scores[k] -= eta * row[k];

            auto x_bar = x;
            auto y_bar = y;
            for (auto &weight : x_bar)
                weight /= t * eta;
            for (auto &weight : y_bar)
                weight /= t * eta;

            const double direct_gap = compute_gap(&payoff, x_bar, y_bar).gap;
            const double score_gap = (
                *std::max_element(row_scores.begin(), row_scores.end())
                + *std::max_element(column_scores.begin(), column_scores.end())
            ) / (t * eta);
            worst_gap_error = std::max(worst_gap_error, std::fabs(direct_gap - score_gap));
            if (first_crossing == 0 && direct_gap <= eps)
                first_crossing = t;
        }
        if (first_crossing != result.first_crossing)
            throw std::runtime_error("first crossing");

        // Adaptive mode must stop at the same crossing and charge only those rounds.
        Rng stop_rng(981);
        options.adaptive = true;
        payoff.reset_counters();
        const auto stopped = run(&payoff, eps, 0.05, &stop_rng, options);
        if (stopped.iterations != first_crossing ||
            payoff.algo_queries() != 12ull * first_crossing)
            throw std::runtime_error("adaptive count");

        Rng cap_rng(981);
        options.cap = 1;
        payoff.reset_counters();
        const auto capped = run(&payoff, eps, 0.05, &cap_rng, options);
        if (capped.iterations != 1 ||
            capped.first_crossing != (first_crossing == 1 ? 1 : 0))
            throw std::runtime_error("cap censoring");

        // Gap tracking must leave the fixed-horizon strategies unchanged.
        Options plain_options;
        Rng plain_rng(981);
        payoff.reset_counters();
        const auto original = run(&payoff, eps, 0.05, &plain_rng, plain_options);
        if (original.x_bar != result.x_bar || original.y_bar != result.y_bar)
            throw std::runtime_error("fixed trajectory changed");
    }
    std::printf(
        "PASS: direct gap at every iteration; first crossing; "
        "fixed/adaptive query counters; cap censoring; unchanged fixed trajectory. "
        "Worst gap error %.17g\n",
        worst_gap_error
    );
}
