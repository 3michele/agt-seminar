#include "instances.hpp"

#include <cstdio>
#include <cstdlib>

bool parse_instance_family(const std::string &name, InstanceFamily *out)
{
    if (name == "uniform") {
        *out = InstanceFamily::UNIFORM;
        return true;
    }
    if (name == "rademacher") {
        *out = InstanceFamily::RADEMACHER;
        return true;
    }
    if (name == "planted") {
        *out = InstanceFamily::PLANTED;
        return true;
    }
    return false;
}

const char *instance_family_name(InstanceFamily family)
{
    switch (family) {
    case InstanceFamily::UNIFORM:
        return "uniform";
    case InstanceFamily::RADEMACHER:
        return "rademacher";
    case InstanceFamily::PLANTED:
        return "planted";
    }
    return "unknown";
}

Matrix make_instance(
    InstanceFamily family,
    int rows,
    int cols,
    std::uint64_t seed,
    double planted_value,
    int *planted_row,
    int *planted_col)
{
    Rng rng(seed);
    Matrix matrix(rows, cols);

    // Default for non-PLANTED families, where these outputs don't apply.
    //
    if (planted_row != nullptr)
        *planted_row = -1;
    if (planted_col != nullptr)
        *planted_col = -1;

    switch (family) {
    case InstanceFamily::UNIFORM: {
        for (int i = 0; i < rows; i++) {
            for (int j = 0; j < cols; j++)
                matrix.set(i, j, rng.uniform(-1.0, 1.0));
        }
        break;
    }
    case InstanceFamily::RADEMACHER: {
        for (int i = 0; i < rows; i++) {
            for (int j = 0; j < cols; j++)
                matrix.set(i, j, (rng.uniform() < 0.5) ? -1.0 : 1.0);
        }
        break;
    }
    case InstanceFamily::PLANTED: {
        if (planted_value <= -1.0 || planted_value >= 1.0) {
            std::fprintf(stderr, "instances: planted value must lie in (-1,1)\n");
            std::abort();
        }

        const int star_row = rng.uniform_int(0, rows - 1);
        const int star_col = rng.uniform_int(0, cols - 1);

        for (int i = 0; i < rows; i++) {
            for (int j = 0; j < cols; j++)
                matrix.set(i, j, rng.uniform(-1.0, 1.0));
        }

        // Row i* is dominated from below by v*, column j* from above.
        //
        for (int j = 0; j < cols; j++)
            matrix.set(star_row, j, rng.uniform(planted_value, 1.0));

        for (int i = 0; i < rows; i++)
            matrix.set(i, star_col, rng.uniform(-1.0, planted_value));

        // Both loops above write the entry (i*,j*).
        //
        // The second write can leave it strictly below v*, which would destroy
        // the saddle property, so the exact value is restored last.
        //
        matrix.set(star_row, star_col, planted_value);

        if (planted_row != nullptr)
            *planted_row = star_row;
        if (planted_col != nullptr)
            *planted_col = star_col;
        break;
    }
    }

    // Finalize the storage layout before handing the matrix to an algorithm.
    //
    matrix.finalize();
    return matrix;
}
