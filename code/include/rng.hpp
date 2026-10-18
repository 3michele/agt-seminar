// Seeded pseudo-random number generation.
//
// A thin wrapper over std::mt19937_64. Every run is reproducible from the
// pair (matrix seed, algorithm seed) recorded in the output CSV.
//
#ifndef AGT_RNG_HPP
#define AGT_RNG_HPP

#include <cstdint>
#include <random>

class Rng
{
public:
    explicit Rng(std::uint64_t seed);

    // Uniform on [0,1).
    //
    double uniform();

    // Uniform on [low,high).
    //
    double uniform(double low, double high);

    // Uniform on {low,...,high}, endpoints included.
    //
    int uniform_int(int low, int high);

private:
    std::mt19937_64 m_engine;
    std::uniform_real_distribution<double> m_unit;
};

#endif
