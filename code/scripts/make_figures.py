"""Regenerate the six report figures from the archived summary CSVs."""

from pathlib import Path

import matplotlib
import numpy as np
import pandas as pd

matplotlib.use('Agg')
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[1]
RESULTS_DIR = ROOT / 'results'
FIGURES_DIR = ROOT / 'figures'
FIGURES_DIR.mkdir(exist_ok=True)

plt.rcParams.update(
    {
        'font.size': 15,
        'axes.titlesize': 16,
        'axes.labelsize': 15,
        'legend.fontsize': 12,
        'figure.dpi': 130,
        'savefig.dpi': 200,
        'pdf.fonttype': 42,
        'axes.spines.top': False,
        'axes.spines.right': False,
    }
)

colors = ['#2468ad', '#d17c13', '#37825b', '#974d91']
accuracies = [0.4, 0.3, 0.2, 0.1]
families = ['uniform', 'rademacher', 'planted']
family_labels = {
    'uniform': 'Uniform',
    'rademacher': 'Rademacher',
    'planted': 'Planted saddle ($v=0.25$)',
}


def save(fig, name):
    temporary = FIGURES_DIR / (name + '.tmp.pdf')
    fig.savefig(temporary, bbox_inches='tight')
    temporary.replace(FIGURES_DIR / (name + '.pdf'))
    fig.savefig(FIGURES_DIR / (name + '.png'), bbox_inches='tight')
    plt.close(fig)


def plot_accuracy(e1):
    fig, axes = plt.subplots(1, 3, figsize=(13.5, 4.4), sharey=True)
    for ax, family in zip(axes, families):
        for accuracy, color in zip(accuracies, colors):
            for delta, line_style in [(0.1, '-'), (0.05, '--')]:
                data = e1[
                    (e1.family == family)
                    & (e1.eps == accuracy)
                    & (e1.delta == delta)
                ].sort_values('n')
                ax.plot(
                    data.n,
                    data.mean_gap / accuracy,
                    line_style,
                    color=color,
                    marker='o',
                    ms=3,
                    label=f'$\\varepsilon={accuracy}$' if delta == 0.1 else None,
                )
        ax.set(
            xscale='log',
            xlabel='Square dimension $n$',
            title=family_labels[family],
            ylim=(0, 0.5),
        )
        ax.set_xticks(
            [16, 64, 256, 1024, 4096],
            labels=['16', '64', '256', '1024', '4096'],
        )
        ax.grid(alpha=0.2)

    axes[0].set_ylabel('Mean gap / $\\varepsilon$')
    axes[0].legend(ncol=2, loc='lower right')
    axes[1].text(
        0.04,
        0.05,
        'Solid: $\\delta=0.1$' + '\n' + 'Dashed: $\\delta=0.05$',
        transform=axes[1].transAxes,
        fontsize=13,
    )
    fig.tight_layout()
    save(fig, 'e1_accuracy_by_dimension')


def plot_gap_histograms(e1_trials):
    fig, axes = plt.subplots(1, 2, figsize=(11, 3.6), sharey=True)
    for ax, delta in zip(axes, [0.05, 0.1]):
        for accuracy, color in zip(accuracies, colors):
            data = e1_trials[
                (e1_trials.family == 'uniform')
                & (e1_trials.n == 4096)
                & (e1_trials.eps == accuracy)
                & (e1_trials.delta == delta)
            ]
            ax.hist(
                data.gap / accuracy,
                bins=np.linspace(0.15, 0.27, 31),
                histtype='step',
                lw=1.7,
                color=color,
                label=f'$\\varepsilon={accuracy}$',
            )
        ax.set(
            title=f'Uniform, $n=4096$, $\\delta={delta}$',
            xlabel='Gap / $\\varepsilon$',
            xlim=(0.15, 0.27),
        )
        ax.grid(alpha=0.18)
        ax.text(
            0.98,
            0.96,
            '100 trials per accuracy\nAll gaps below ' + '$\\varepsilon$',
            transform=ax.transAxes,
            ha='right',
            va='top',
            fontsize=13,
        )
    axes[0].set_ylabel('Trials')
    axes[0].legend(loc='upper left')
    fig.tight_layout()
    save(fig, 'e1_uniform_n4096_gaps')


def plot_trajectories(trajectories):
    fig, axes = plt.subplots(1, 4, figsize=(13.5, 3.6), sharey=True)
    for ax, accuracy, color in zip(axes, accuracies, colors):
        data = trajectories[
            (trajectories.family == 'uniform')
            & (trajectories.n == 4096)
            & (trajectories.eps == accuracy)
        ]
        for trial, trial_points in data.groupby('trial'):
            trial_points = trial_points.sort_values('t')
            ax.loglog(
                trial_points.t, trial_points.gap, color=color, alpha=0.14, lw=0.7
            )

        iterations = np.geomspace(1, data.t.max(), 180)
        bound = (
            4 * np.log(4096 ** 2 / 0.05) / (iterations * accuracy)
            + 0.75 * accuracy
        )
        ax.loglog(
            iterations, bound, '--',
            color='#333333', lw=1.3, label='Fixed-time bound',
        )
        ax.axhline(
            accuracy,
            color='black',
            linestyle=':',
            lw=1.2,
            label='Target $\\varepsilon$',
        )
        ax.set(title=f'$\\varepsilon={accuracy}$', xlabel='Iteration $t$', ylim=(0.01, 3))
        ax.grid(alpha=0.15, which='major')
    axes[0].set_ylabel('Duality gap')
    axes[-1].legend(loc='upper right')
    fig.tight_layout()
    save(fig, 'e1_uniform_n4096_trajectories')


def plot_fixed_queries(e2):
    fig, axes = plt.subplots(1, 2, figsize=(11.5, 4.0), sharey=True)
    for ax, delta in zip(axes, [0.05, 0.1]):
        for accuracy, color in zip(accuracies, colors):
            data = e2[(e2.eps == accuracy) & (e2.delta == delta)].sort_values('n')
            ax.loglog(
                data.n, data.ratio, 'o-',
                ms=4, color=color, label=f'$\\varepsilon={accuracy}$',
            )
            exact = (
                2 * np.ceil(16 / accuracy ** 2 * np.log(data.n.to_numpy() ** 2 / delta))
                / data.n
            )
            ax.plot(data.n, exact, 'x', color='black', ms=5, alpha=0.6)
        ax.axhline(1, color='black', linestyle=':', lw=1.2)
        ax.set(xlabel='Square dimension $n$', title=f'Fixed horizon, $\\delta={delta}$')
        ax.grid(alpha=0.2, which='major')
        ax.legend()
    axes[0].set_ylabel('Entry queries / $n^2$')
    fig.tight_layout()
    save(fig, 'e2_fixed_query_scaling')


def plot_adaptive_queries(e3):
    fig, axes = plt.subplots(1, 3, figsize=(13.5, 4.4), sharey=True)
    for ax, family in zip(axes, families):
        for accuracy, color in zip(accuracies, colors):
            data = e3[(e3.family == family) & (e3.eps == accuracy)].sort_values('n')
            ax.loglog(
                data.n, data.mean_ratio, 'o-',
                ms=4, color=color, label=f'$\\varepsilon={accuracy}$',
            )
            ax.fill_between(
                data.n, data.min_ratio, data.max_ratio, color=color, alpha=0.13
            )
        ax.axhline(1, color='black', linestyle=':', lw=1.2)
        ax.set(title=family_labels[family], xlabel='Square dimension $n$')
        ax.grid(alpha=0.2, which='major')
        ax.set_xticks([32, 512, 8192, 32768], labels=['32', '512', '8192', '32768'])
        ax.tick_params(axis='x', labelsize=13)
    axes[0].set_ylabel('Adaptive queries / $n^2 = 2\\tau/n$')
    axes[0].legend(ncol=2, loc='upper right')
    fig.tight_layout()
    save(fig, 'e3_adaptive_query_scaling')


def plot_query_savings(e3):
    fig, axes = plt.subplots(1, 3, figsize=(13.5, 4.2), sharey=True)
    for ax, family in zip(axes, families):
        for accuracy, color in zip(accuracies, colors):
            data = e3[(e3.family == family) & (e3.eps == accuracy)].sort_values('n')
            ax.semilogx(
                data.n,
                data.fixed_to_adaptive,
                'o-',
                color=color,
                ms=4,
                label=f'$\\varepsilon={accuracy}$',
            )
        ax.set(title=family_labels[family], xlabel='Square dimension $n$')
        ax.grid(alpha=0.2)
        ax.axhline(1, color='black', linestyle=':', lw=1)
    axes[0].set_ylabel('Fixed queries /\nmean adaptive queries')
    axes[0].legend(ncol=2)
    fig.tight_layout()
    save(fig, 'e3_query_savings')


def main():
    e1 = pd.read_csv(RESULTS_DIR / 'e1_summary.csv')
    e1_trials = pd.read_csv(RESULTS_DIR / 'e1_trials.csv')
    trajectories = pd.read_csv(RESULTS_DIR / 'trajectories.csv')
    e2 = pd.read_csv(RESULTS_DIR / 'e2_preserved.csv')
    e3 = pd.read_csv(RESULTS_DIR / 'e3_summary.csv')

    plot_accuracy(e1)
    plot_gap_histograms(e1_trials)
    plot_trajectories(trajectories)
    plot_fixed_queries(e2)
    plot_adaptive_queries(e3)
    plot_query_savings(e3)
    print('Wrote 6 figures, PDF and PNG.')


if __name__ == '__main__':
    main()
