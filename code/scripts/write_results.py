"""Validate the complete seminar dataset and rebuild its annotated results log."""

import math
from pathlib import Path

import pandas as pd

ROOT = Path(__file__).resolve().parents[1]
RESULTS_DIR = ROOT / 'results'
OUTPUT_DIR = ROOT
OUTPUT_DIR.mkdir(exist_ok=True)


def main():
    e1_summary = pd.read_csv(RESULTS_DIR / 'e1_summary.csv')
    e3_summary = pd.read_csv(RESULTS_DIR / 'e3_summary.csv')
    e3_trials = pd.read_csv(RESULTS_DIR / 'e3_trials.csv')
    e2 = pd.read_csv(RESULTS_DIR / 'e2_preserved.csv')
    assert len(e1_summary) == 168
    assert e1_summary.trials.eq(100).all()
    assert e1_summary.successes.eq(100).all()
    assert len(e3_summary) == 132
    assert len(e3_trials) == 10080
    assert e3_summary.censored.eq(0).all()

    trials_by_dimension = [
        (32, 100),
        (64, 100),
        (128, 100),
        (256, 100),
        (512, 100),
        (1024, 100),
        (2048, 100),
        (4096, 100),
        (8192, 25),
        (16384, 10),
        (32768, 5),
    ]
    for n, expected_trials in trials_by_dimension:
        dimension_summary = e3_summary[e3_summary.n == n]
        assert len(dimension_summary) == 12
        assert dimension_summary.trials.eq(expected_trials).all()

    for row in e2.itertuples():
        horizon = math.ceil(16 / row.eps ** 2 * math.log(row.n ** 2 / row.delta))
        assert row.queries == 2 * row.n * horizon

    for _, trial_group in e3_trials.groupby(['n', 'family', 'eps']):
        assert sorted(trial_group.trial) == list(range(len(trial_group)))
    large = e3_trials[(e3_trials.n == 32768) & (e3_trials.family != 'rademacher')]
    assert (large.eps - large.gap_tau).min() > 2 ** (-24)

    text = (
        'EXPERIMENTAL EVALUATION - COMPLETE RESULTS AND RECONSTRUCTION NOTES\n'
        'Execution date: 14 October 2026\n'
        'All counts below refer to actual executed runs, except where explicitly identified as preserved '
        'aggregate records or analytic formulas.\n'
        '\n'
        '1. SCOPE AND OUTCOME\n'
        'The classical two-distribution multiplicative-weights algorithm (Algorithm 4) was evaluated on '
        'square matrix games. E1 measures accuracy at a prescribed horizon. E2 checks deterministic '
        'entry-query accounting. E3 measures entry queries at the first satisfactory gap.\n'
        '\n'
        'E1: 168 configurations, 100 trials in each, 16,800/16,800 successful fixed-horizon outcomes.\n'
        'E2: 88 square configurations; every preserved measured counter equals 2*n*T exactly.\n'
        'E3: 132 configurations and 10,080 recorded trajectories; all reached the gap threshold. No run '
        'was censored by the cap. Every first crossing occurred before T_delta=0.1 in this dataset.\n'
        '\n'
        '2. DEFINITIONS AND PARAMETERS\n'
        'Alice maximizes, Bob minimizes. h(x,y)=x^T A y.\n'
        'L(x)=min_j (A^T x)_j; U(y)=max_i (Ay)_i.\n'
        'gap(x,y)=U(y)-L(x). The two unilateral improvement gains sum to the gap, so gap<=epsilon '
        'certifies both an epsilon-Nash equilibrium and an epsilon-optimal pair. The gap criterion is '
        'sufficient, not necessary, for the individual-regret definition of epsilon-Nash.\n'
        '\n'
        'epsilon in {0.4,0.3,0.2,0.1}: requested gap accuracy.\n'
        'delta in {0.1,0.05}: upper bound on the failure probability in the fixed-horizon theorem.\n'
        'eta=epsilon/4, unchanged in all experiments.\n'
        'T_delta=ceil(16*epsilon^(-2)*ln(n^2/delta)); natural logarithm.\n'
        "The theorem gives P(gap_T<=epsilon)>=1-delta for every fixed input matrix, over the algorithm's "
        'randomness.\n'
        'Delta DOES affect the fixed-horizon total query count through T. Delta does not affect the '
        'learning rate, per-round query count, or adaptive stopping rule.\n'
        '\n'
        'At every iteration t>=1:\n'
        "- sample Alice's row and Bob's column independently from Gibbs distributions computed from the "
        'SAME pre-update state;\n'
        '- increment X[row] and Y[column] by eta;\n'
        '- U += eta*A[:,column]; V -= eta*A[row,:];\n'
        '- x(t)=X/(t*eta), y(t)=Y/(t*eta);\n'
        '- gap_t=(max(U)+max(V))/(t*eta).\n'
        '\n'
        'The score-based gap check requires zero additional matrix queries and O(n) arithmetic work. One '
        'row plus one column is charged per iteration: 2*n entry queries, including repeated accesses '
        'and the intersection twice. The query model does not count distinct coordinates only. Matrix '
        'construction, layout preparation, independent full-matrix validation, and plotting are '
        'excluded. There is no claim of a wall-clock speedup relative to input construction.\n'
        '\n'
        'E3 stopping time:\n'
        'tau=min{t>=1: gap(x(t),y(t))<=epsilon}.\n'
        'If no such iteration is observed, tau is right-censored. The cap is\n'
        'C=100*ceil(16*epsilon^(-2)*ln(n^2/0.05)).\n'
        'The reference 0.05 only defines the cap; E3 has no delta sweep.\n'
        'A run reaching C without crossing has a mathematical stopping time tau>C; the raw CSV uses '
        'tau=0, gap_tau=-1 and queries_tau=0 as censoring sentinels. It is never counted as tau=C '
        'convergence. This did not occur.\n'
        'Q_adaptive=2*n*tau. The scan occurs EVERY iteration, not merely at trajectory checkpoints.\n'
        'Q_fixed=2*n*T_delta. E1 continues to T_delta even if an earlier gap passes.\n'
        'There is no deterministic ordering of tau and T. The theorem implies P(tau<=T_delta)>=1-delta, '
        'since success at T_delta implies at least one crossing by T_delta.\n'
        'A first crossing does not imply that every later iterate also passes; the gap need not be '
        'monotone.\n'
        '\n'
        '3. CONFIGURATION GRID AND DEPENDENCE STRUCTURE\n'
        'E1 dimensions: {16,64,256,512,1024,2048,4096}.\n'
        'Families: Uniform, Rademacher, Planted. Four epsilons and two deltas. 7*3*4*2=168 '
        'configurations. N=100 for EACH configuration.\n'
        'E2 dimensions: {32,64,128,256,512,1024,2048,4096,8192,16384,32768}. Uniform family, four '
        'epsilons and two deltas. 11*4*2=88 configurations. One measured trial per configuration '
        'suffices because the counter is deterministic.\n'
        'E3 dimensions: same 11 dimensions as E2, all three families, four epsilons, no delta sweep. 132 '
        'configurations.\n'
        'E3 trials per configuration: N=100 for n<=4096, N=25 for n=8192, N=10 for n=16384, N=5 for '
        'n=32768.\n'
        'No rectangular results enter the chapter or the new figures.\n'
        '\n'
        'For n in {512,1024,2048,4096}, a single joint trajectory records the first crossing and both E1 '
        'horizons. Thus the 9,600 E1 outcomes at these sizes come from 4,800 trajectories. They also '
        'supply 4,800 of the E3 observations; do not count them twice as independent executions.\n'
        'E3 at n in {32,64,128,256} uses 4,800 separate adaptive trajectories.\n'
        'E3 at n>=8192 uses 480 trajectories. Within one family/size/trial, all four epsilons share an '
        'input matrix but use different algorithm seeds. Each individual configuration has independent '
        'trial seeds. Do not pool different epsilons or deltas as independent replicates for confidence '
        'intervals.\n'
        '\n'
        '4. INSTANCE FAMILIES\n'
        'Uniform: independently generated U[-1,1] entries, subject to the finite-precision storage '
        'described below.\n'
        'Rademacher: independent signs, P(-1)=P(+1)=1/2.\n'
        'Planted: v=0.25 in ALL reported configurations. Choose a random row i* and column j*, fill a '
        'uniform matrix, redraw saddle row entries in [v,1] and saddle column entries in [-1,v], and '
        "restore A[i*,j*]=v. Alice's pure row guarantees >=v and Bob's pure column guarantees <=v, hence "
        'game value v*=v.\n'
        '\n'
        "The supplied repository's default planted value was 0.25. Preliminary development runs at v=0 "
        'were excluded and replaced by complete v=0.25 runs; no reported statistic mixes these settings.\n'
        '\n'
        '5. REPRODUCIBILITY AND NUMERICAL REPRESENTATION\n'
        'Archived measurement compiler: GCC 13.3.0, C++23, -O3, without -ffast-math.\n'
        "RNG: std::mt19937_64, using the repository's Rng and GibbsSampler implementations. Payoff "
        'generation and algorithm sampling use separate seeds.\n'
        'Ordinary new trajectory seeds are the little-endian integer formed from the first eight bytes '
        'of SHA256 of:\n'
        '  agt-20261014:KIND:MODE:FAMILY:N:EPS:TRIAL\n'
        "KIND is matrix or algorithm; MODE is joint or adaptive; EPS uses Python's standard string for "
        '.4/.3/.2/.1 (0.4 etc.).\n'
        'Large-size base seeds use:\n'
        '  agt-20261014-large:KIND:FAMILY:N:TRIAL\n'
        'The algorithm seed for epsilon index k in [0.4,0.3,0.2,0.1] is base+k*1000000007 modulo 2^64. '
        'Every actual seed is also present in the per-trial log, which is authoritative.\n'
        '\n'
        'Scores, weights, and gap arithmetic use double precision. Matrix entries use double precision '
        'through n=16384. At n=32768, entries use float32 (4 GiB for the matrix), converted to double '
        'when read. This storage change does not alter the update rule or query charges. Each rounded '
        'payoff differs from its generated double value by at most 2^-25, so for any fixed (x,y) the gap '
        'perturbation is at most 2^-24=5.960464477539063e-8. All Uniform and Planted stopping margins at '
        'n=32768 exceed this bound. Rademacher entries and the planted value 0.25 are exact in float32.\n'
        'The stopping test uses the computed floating-point gap <= epsilon without adding a success '
        'tolerance. Near-equality at rational Rademacher gaps can be affected by machine rounding; the '
        'reported tau is the implemented first crossing.\n'
        '\n'
        'Double-precision storage keeps a transposed copy for fast column reads. The current code '
        'uses unlinked /tmp memory-mapped files when either double copy exceeds 2 GiB; it uses '
        'compact row-major float32 at n=32768. Layout affects runtime but not the '
        'represented entries, sampled trajectory, or query counter. Aborted storage benchmarks and all '
        'pilot runs are excluded from the datasets.\n'
        '\n'
        '6. VALIDATION\n'
        "The repository's cross-checks passed for incremental scores, query counters, planted saddle "
        'constraints, Gibbs sampling under extreme scores, and the gap identity.\n'
        'Additional checks independently recomputed the full gap at EVERY iteration on small games, '
        'checked the FIRST crossing, fixed/adaptive counters, a censored cap, and equality of the '
        'fixed-horizon strategies with and without stopping instrumentation. These passed in both normal '
        'and compact storage modes.\n'
        'For the recorded grid, full-matrix validations were performed on trial 0 of every new '
        'configuration (at the first crossing and, for joint trajectories, both prescribed horizons). '
        'All measured counters match 2*n*t. Separate validation counters are retained.\n'
    )
    text += (
        'Maximum absolute difference between direct and incremental gap calculations: '
        f'{e3_trials.direct_gap_error.max():.17g}.\n'
    )
    text += (
        'Runtime fields include instrumentation and, when enabled, independent validation. Matrix '
        'generation time may be repeated in the four records sharing that matrix. Do not sum these '
        "records' generation times as four separate constructions, or use these fields as an unbiased "
        'algorithm-only timing comparison.\n'
        '\n'
        '7. STATISTICAL INTERPRETATION AND PRESENTATION NOTES\n'
        'Each E1 configuration has success 100/100 and a 95% Wilson score interval [0.9630065,1]. This '
        'is evidence for the joint test-instance/algorithm distribution, not a proof of the worst-case '
        'theorem or of zero failure probability.\n'
        'E2 only verifies deterministic accounting; its curves and finite-size crossover points follow '
        'from the exact formula.\n'
        'E3 measures genuine variation in hitting times. Plot lines are sample means, shaded ranges are '
        'observed minima/maxima, NOT confidence intervals. Largest-size results are exploratory (five '
        'trials each).\n'
        'Q<n^2 at a tested dimension means fewer queries than one full matrix scan. Asymptotic '
        'sublinearity requires Q/n^2 -> 0 at fixed epsilon and delta; this is established analytically, '
        'not by the finite grid alone.\n'
        'The uncapped adaptive scheme inherits P(tau>t)<=min(1,n^2*exp(-epsilon^2*t/16)); summing the '
        'tail gives expected O(n*epsilon^-2*log n) queries for n>=2. This applies to exact-arithmetic '
        'analysis of the same two-distribution updates.\n'
        'Do not call E3 an implementation of the original skew-symmetric algorithm: it is Algorithm 4 '
        'with an observed-gap stopping rule.\n'
        'The fixed-time gap bound 4*ln(n^2/delta)/(t*epsilon)+3*epsilon/4 is pointwise in t, not '
        'simultaneous over a plotted trajectory.\n'
        '\n'
        'Largest-size result at n=32768, epsilon=0.1 (five trials per family):\n'
    )
    largest = e3_summary[(e3_summary.n == 32768) & (e3_summary.eps == 0.1)]
    for row in largest.sort_values('family').itertuples():
        text += (
            f'  {row.family}: mean tau={row.mean_tau:.1f}, '
            f'sample sd={row.sd_tau:.4f}, range=[{row.min_tau},{row.max_tau}], '
            f'mean queries={row.mean_queries:.1f}, mean Q/n^2={row.mean_ratio:.6f}, '
            f'fixed(delta=.05)/mean-adaptive={row.fixed_to_adaptive:.4f}.\n'
        )
    text += (
        '\n'
        'A final gap close to 0.2*epsilon does not imply a correspondingly short first-crossing time. In '
        'this grid, planted matrices have final gaps similar to Uniform but longer first-crossing times. '
        'Rademacher has the largest final gaps among the three tested families; this is not a proof that '
        'the family is worst-case over all admissible matrices.\n'
        '\n'
        '8. FIGURE GUIDE\n'
        'figures/e1_accuracy_by_dimension.pdf: mean gap/epsilon versus n, all E1 families/parameters. '
        'Solid delta=.1, dashed delta=.05.\n'
        'figures/e1_uniform_n4096_gaps.pdf: final normalized-gap histograms, 100 trials per histogram. '
        'Horizontal range zooms around observations; threshold 1 is outside the view.\n'
        'figures/e1_uniform_n4096_trajectories.pdf: all 100 Uniform trajectories per epsilon at n=4096, '
        'geometric checkpoints plus first crossing and both horizons. E3 uses every iteration even '
        'though plotting is sparse.\n'
        'figures/e2_fixed_query_scaling.pdf: preserved measured counts versus exact 2*n*T; both deltas.\n'
        'figures/e3_adaptive_query_scaling.pdf: mean adaptive query ratio, observed min/max shading, all '
        'families/accuracies.\n'
        'figures/e3_query_savings.pdf: T_delta=.05 / mean(tau); ratio of mean query costs, not mean of '
        'individual ratios and not runtime speedup.\n'
        'All figures also have PNG copies for slides.\n'
        '\n'
        '9. DATA PROVENANCE AND FILES\n'
        'The original external sos.txt is the source of the 72 historical square E1 aggregate records '
        '(7,200 outcomes) and all 88 square E2 records. That input and individual historical CSVs are '
        'not included in this checkout. Its extracted aggregates are retained in e1_preserved.csv '
        'and e2_preserved.csv at their original precision; historical standard deviations, '
        'extrema, and individual seeds/results are not fabricated. The original two PDFs are retained in '
        'figures/original/ in the packaged repository.\n'
        'All additional outcomes are measured and preserved with seeds and counters in the files listed '
        'below. Original rectangular measurements are excluded from all summaries here. The external '
        'report and its LaTeX sources are not included in this checkout.\n'
        '- results/e1_preserved.csv: 72 supplied aggregate records.\n'
        '- results/e2_preserved.csv: 88 supplied measured query counts.\n'
        '- results/e1_summary.csv: complete 168-configuration E1 summary.\n'
        '- results/e1_trials.csv: 9,600 individual joint-trajectory E1 observations.\n'
        '- results/e3_summary.csv: complete 132-configuration adaptive summary.\n'
        '- results/e3_trials.csv: all 10,080 adaptive records, including seeds and validation errors.\n'
        '- results/trajectories.csv: saved gap checkpoints, first crossings, horizons and counters.\n'
        '- results/runs/: atomic raw per-trajectory output; large files contain four RUN blocks for four '
        'epsilons.\n'
        'The reported chapter is a single integrated experimental account. This audit file retains '
        'provenance so the results can be reconstructed honestly.\n'
        '\n'
        '10. COMPLETE CONFIGURATION LOGS\n'
        'E1 (CSV; blank historical sd/min/max means unavailable, not zero):\n'
    )
    text += (RESULTS_DIR / 'e1_summary.csv').read_text()
    text += (
        '\nE2 (CSV; preserved measured counts):\n'
        + (RESULTS_DIR / 'e2_preserved.csv').read_text()
    )
    text += (
        '\nE3 (CSV; sample standard deviation, observed ranges):\n'
        + (RESULTS_DIR / 'e3_summary.csv').read_text()
    )
    text += '\n11. VALIDATION LOGS\n'
    for name in ['adaptive_checks.log', 'compact_checks.log']:
        text += name + '\n' + (RESULTS_DIR / name).read_text() + '\n'
    text += (
        '\n12. COMPLETE NEW PER-TRIAL LOG\n'
        'E1 observations (paired horizons share a seed pair):\n'
        + (RESULTS_DIR / 'e1_trials.csv').read_text()
    )
    text += (
        '\nE3 trajectories (seeds are exact unsigned 64-bit integers):\n'
        + (RESULTS_DIR / 'e3_trials.csv').read_text()
    )
    (OUTPUT_DIR / 'results.txt').write_text(text)
    print(
        'Wrote results.txt:',
        len(text.encode()),
        'bytes; completeness and formula checks passed.',
    )


if __name__ == '__main__':
    main()
