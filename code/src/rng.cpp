#include "rng.hpp"

Rng::Rng(std::uint64_t seed) :
    m_engine(seed),
    m_unit(0.0, 1.0)
{
}

double Rng::uniform()
{
    return m_unit(m_engine);
}

double Rng::uniform(double low, double high)
{
    return low + (high - low) * m_unit(m_engine);
}

int Rng::uniform_int(int low, int high)
{
    const int span = high - low + 1;
    int value = low + (int)(m_unit(m_engine) * (double)span);

    // Clamp a possible roundoff at the upper endpoint.
    if (value > high)
        value = high;

    return value;
}
