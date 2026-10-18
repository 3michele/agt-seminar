// Duality-gap quantities of the experimental plan.
//
//     U(y)      = max_i (Ay)_i
//     L(x)      = min_j (A^T x)_j
//     h(x,y)    = x^T A y
//     gap(x,y)  = U(y) - L(x)
//
// and the identity gap = (U - h) + (h - L), i.e. the sum of Alice's and Bob's
// regrets.
//
#ifndef AGT_VALIDATION_HPP
#define AGT_VALIDATION_HPP

#include "matrix.hpp"

#include <vector>

struct GapReport
{
    double upper;             // U(y)
    double lower;             // L(x)
    double payoff;            // h(x,y)
    double gap;               // U(y) - L(x)
    double alice_regret;      // U(y) - h(x,y)
    double bob_regret;        // h(x,y) - L(x)
    double identity_residual; // |gap - (alice_regret + bob_regret)|
};

// x and y must be probability vectors of lengths rows() and cols().
// Reads every entry once, charging rows()*cols() to the measurement counter.
// Sets the count mode to ALGORITHM before returning.
//
GapReport compute_gap(
    const Matrix *payoff,
    const std::vector<double> &x,
    const std::vector<double> &y
);

#endif
