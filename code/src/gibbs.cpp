#include "gibbs.hpp"

#include <cmath>

// m_prefix is sized once here and reused by every sample() call, since size
// is fixed for the sampler's lifetime; this avoids a reallocation per iteration.
//
GibbsSampler::GibbsSampler(int size) :
    m_size(size),
    m_prefix((std::size_t)size, 0.0)
{
}

int GibbsSampler::sample(const double *scores, double coefficient, Rng *rng)
{
    // Largest exponent, subtracted before exponentiating.
    //
    double largest = coefficient * scores[0];
    for (int i = 1; i < m_size; i++) {
        const double value = coefficient * scores[i];
        if (value > largest)
            largest = value;
    }

    // Unnormalized weights and their prefix sums in one pass.
    //
    // The shift makes every exponent nonpositive, so no term can overflow.
    // The largest weight is exactly one.
    //
    double running = 0.0;
    for (int i = 0; i < m_size; i++) {
        running += std::exp(coefficient * scores[i] - largest);
        m_prefix[i] = running;
    }

    const double target = rng->uniform() * running;

    // Smallest index with prefix[index] > target.
    //
    int low = 0;
    int high = m_size - 1;
    while (low < high) {
        const int middle = low + (high - low) / 2;
        if (m_prefix[middle] > target)
            high = middle;
        else
            low = middle + 1;
    }

    return low;
}
