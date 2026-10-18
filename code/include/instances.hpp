// Test-instance families.
//
//   UNIFORM      A_ij ~ U[-1,1].
//   RADEMACHER   A_ij = +-1 with Pr = 1/2
//   PLANTED      pure saddle point at (i*,j*), i.e., NE, with known value v*
//
#ifndef AGT_INSTANCES_HPP
#define AGT_INSTANCES_HPP

#include "matrix.hpp"
#include "rng.hpp"

#include <string>

enum class InstanceFamily
{
    UNIFORM,
    RADEMACHER,
    PLANTED
};

bool parse_instance_family(const std::string &name, InstanceFamily *out);
const char *instance_family_name(InstanceFamily family);

// Build an instance. planted_value is used only by PLANTED and must lie
// strictly inside (-1,1).
//
// The returned matrix is ready for counted reads; its storage is finalized.
//
// planted_row/planted_col report where the saddle was placed (PLANTED only). If
// this is not needed, nullptr can be specified.
//
Matrix make_instance(
    InstanceFamily family,
    int rows,
    int cols,
    std::uint64_t seed,
    double planted_value,
    int *planted_row,
    int *planted_col
);

#endif
