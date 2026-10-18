#!/usr/bin/env bash
# Convenience commands for the final square-matrix experiments.
set -euo pipefail
cd "$(dirname "$0")/.."

case "${1:-help}" in
    check)
        make -j4 check smoke
        ;;
    validate)
        python3 scripts/run_augmented_grid.py --validate-only
        python3 scripts/analyze_results.py
        ;;
    recorded)
        make -j4 all
        python3 scripts/run_augmented_grid.py
        ;;
    fixed)
        make -j4 main
        python3 scripts/run_fixed_grid.py e1
        python3 scripts/run_fixed_grid.py e2
        ;;
    plots)
        make figures
        ;;
    log)
        make log
        ;;
    help|--help|-h)
        echo "usage: $0 {check|validate|recorded|fixed|plots|log}"
        echo "recorded/fixed can execute the full grid; see README.md first."
        ;;
    *)
        echo "unknown command: $1 (use --help)" >&2
        exit 2
        ;;
esac
