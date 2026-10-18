// Payoff matrix and its query counters.
//
// Two counters are maintained:
//
//   algo_queries         reads structurally required by an algorithm;
//   measurement_queries  reads used only for validation and plotting.
//
// Only algo_queries is considered for the sublinearity experiment.
//
#ifndef AGT_MATRIX_HPP
#define AGT_MATRIX_HPP

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

struct MatrixStorageDeleter
{
    std::size_t bytes = 0;
    bool mapped = false;

    void operator()(double *ptr) const;
};

using MatrixStorage = std::unique_ptr<double[], MatrixStorageDeleter>;

// Which counter a read is charged to.
//
enum class CountMode
{
    ALGORITHM,
    MEASUREMENT
};

class Matrix
{
public:
    Matrix(int rows, int cols);

    int rows() const
    {
        return m_rows;
    }

    int cols() const
    {
        return m_cols;
    }

    // Uncounted access for input construction, dumps and development checks.
    // Algorithm queries and reported validation must use counted reads.
    //
    double raw(int i, int j) const
    {
        const auto index = (std::size_t)i * m_cols + j;
        if (m_compact_mode)
            return (double)m_compact[index];
        return m_row_major[index];
    }

    void set(int i, int j, double value);

    // Prepare the read layout after generation. Double storage includes a
    // column-major copy; compact float storage keeps a single row-major copy.
    //
    void finalize();

    // Counted reads. The output buffer must hold cols() entries for a row and
    // rows() entries for a column.
    //
    void read_row(int i, double *out) const;
    void read_column(int j, double *out) const;

    void set_count_mode(CountMode mode) const
    {
        m_mode = mode;
    }

    // Clear both counters without changing the matrix or the counting mode.
    void reset_counters() const;

    std::uint64_t algo_queries() const
    {
        return m_algo_queries;
    }

    std::uint64_t measurement_queries() const
    {
        return m_measurement_queries;
    }

private:
    void charge(std::uint64_t amount) const;

    int m_rows;
    int m_cols;
    bool m_compact_mode;
    std::vector<float> m_compact;
    MatrixStorage m_row_major;
    MatrixStorage m_column_major;
    bool m_finalized;

    mutable CountMode m_mode;
    mutable std::uint64_t m_algo_queries;
    mutable std::uint64_t m_measurement_queries;
};

#endif
