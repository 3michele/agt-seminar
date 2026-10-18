// Numerically stable Gibbs sampling.
//
// For a score vector s the sampler computes
//
//     z_i = s_i - max_j s_j,      w_i = exp(z_i),
//
// normalizes, and draws an index by prefix sum and binary search.
//
#ifndef AGT_GIBBS_HPP
#define AGT_GIBBS_HPP

#include "rng.hpp"

#include <vector>

class GibbsSampler
{
public:
    explicit GibbsSampler(int size);

    // Draw an index from the distribution proportional to
    // exp(coefficient * scores[i]).
    //
    int sample(const double *scores, double coefficient, Rng *rng);

private:
    int m_size;
    std::vector<double> m_prefix; // scratch buffer, reused across calls
};

#endif
