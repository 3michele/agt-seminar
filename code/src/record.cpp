#include "record.hpp"

RunRecord::RunRecord() :
    experiment(),
    family(),
    matrix_seed(0),
    algo_seed(0),
    trial(0),
    rows(0),
    cols(0),
    eps(0.0),
    rho(0.0),
    eta(0.0),
    iterations(0),
    algo_queries(0),
    measurement_queries(0),
    runtime_seconds(0.0),
    has_gap(false),
    upper(0.0),
    lower(0.0),
    payoff(0.0),
    gap(0.0),
    identity_residual(0.0),
    certificate_satisfied(true)
{
}

// The column list here and the field order in write_record must match
// exactly; we do not check this.
//
void write_record_header(std::FILE *out)
{
    std::fprintf(out,
        "experiment,family,matrix_seed,algo_seed,trial,"
        "m,n,eps,rho,eta,T,"
        "algo_queries,measurement_queries,runtime_seconds,"
        "upper,lower,payoff,gap,identity_residual,"
        "certificate_satisfied\n"
    );
}

static void write_double_or_na(std::FILE *out, bool present, double value)
{
    if (present)
        std::fprintf(out, "%.17g", value);
    else
        std::fprintf(out, "NA");
}

void write_record(std::FILE *out, const RunRecord &record)
{
    std::fprintf(
        out,
        "%s,%s,%llu,%llu,%d,%d,%d,%.17g,%.17g,%.17g,%lld,%llu,%llu,%.17g,",
        record.experiment.c_str(),
        record.family.c_str(),
        static_cast<unsigned long long>(record.matrix_seed),
        static_cast<unsigned long long>(record.algo_seed),
        record.trial,
        record.rows,
        record.cols,
        record.eps,
        record.rho,
        record.eta,
        record.iterations,
        static_cast<unsigned long long>(record.algo_queries),
        static_cast<unsigned long long>(record.measurement_queries),
        record.runtime_seconds
    );

    write_double_or_na(out, record.has_gap, record.upper);
    std::fprintf(out, ",");
    write_double_or_na(out, record.has_gap, record.lower);
    std::fprintf(out, ",");
    write_double_or_na(out, record.has_gap, record.payoff);
    std::fprintf(out, ",");
    write_double_or_na(out, record.has_gap, record.gap);
    std::fprintf(out, ",");
    write_double_or_na(out, record.has_gap, record.identity_residual);

    std::fprintf(out, ",%d\n", record.certificate_satisfied ? 1 : 0);
}

void write_trajectory_header(std::FILE *out)
{
    std::fprintf(out, "experiment,trial,eps,rho,m,n,iteration,gap\n");
}

void write_trajectory_row(
    std::FILE *out,
    const std::string &experiment,
    int trial,
    double eps,
    double rho,
    int m,
    int n,
    long long iteration,
    double gap)
{
    std::fprintf(
        out,
        "%s,%d,%.17g,%.17g,%d,%d,%lld,%.17g\n",
        experiment.c_str(),
        trial,
        eps,
        rho,
        m,
        n,
        iteration,
        gap
    );
}
