#include "matrix.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

#include <sys/mman.h>
#include <unistd.h>

void MatrixStorageDeleter::operator()(double *ptr) const
{
    if (!ptr)
        return;
    if (mapped)
        munmap(ptr, bytes);
    else
        delete[] ptr;
}

static MatrixStorage allocate_matrix(std::size_t count)
{
    const auto bytes = count * sizeof(double);
    if (bytes <= 2ull * 1024 * 1024 * 1024) {
        return MatrixStorage(new double[count](), {bytes, false});
    }

    // Back large allocations with an unlinked temporary file. The mapping
    // remains valid until the storage deleter releases it.
    char path[] = "/tmp/agt-matrix-XXXXXX";
    const int fd = mkstemp(path);
    if (fd < 0)
        throw std::runtime_error("matrix temporary file failed");
    unlink(path);
    if (ftruncate(fd, bytes) != 0) {
        close(fd);
        throw std::runtime_error("matrix size failed");
    }
    void *mapped = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (mapped == MAP_FAILED)
        throw std::runtime_error("matrix mapping failed");
    return MatrixStorage(static_cast<double *>(mapped), {bytes, true});
}

Matrix::Matrix(int rows, int cols) :
    m_rows(rows),
    m_cols(cols),
    m_compact_mode(rows >= 32768 || std::getenv("AGT_COMPACT_MATRIX") != nullptr),
    m_compact(m_compact_mode ? (std::size_t)rows * cols : 0),
    m_row_major(
        m_compact_mode
            ? MatrixStorage(nullptr, {})
            : allocate_matrix((std::size_t)rows * cols)
    ),
    m_finalized(false),
    m_mode(CountMode::ALGORITHM),
    m_algo_queries(0),
    m_measurement_queries(0)
{
}

void Matrix::set(int i, int j, double value)
{
    if (m_compact_mode)
        m_compact[(std::size_t)i * m_cols + j] = (float)value;
    else
        m_row_major[(std::size_t)i * m_cols + j] = value;
    m_finalized = false;
}

void Matrix::finalize()
{
    if (m_compact_mode) {
        m_finalized = true;
        return;
    }
    m_column_major = allocate_matrix((std::size_t)m_rows * m_cols);

    // Transposition is input preparation, before either query counter is used.
    const int block = m_rows >= 8192 ? 512 : 32;
    for (int i0 = 0; i0 < m_rows; i0 += block) {
        for (int j0 = 0; j0 < m_cols; j0 += block) {
            for (int i = i0; i < std::min(i0 + block, m_rows); ++i) {
                for (int j = j0; j < std::min(j0 + block, m_cols); ++j) {
                    m_column_major[(std::size_t)j * m_rows + i] =
                        m_row_major[(std::size_t)i * m_cols + j];
                }
            }
        }
    }

    m_finalized = true;
}

void Matrix::charge(std::uint64_t amount) const
{
    if (m_mode == CountMode::ALGORITHM)
        m_algo_queries += amount;
    else
        m_measurement_queries += amount;
}

void Matrix::reset_counters() const
{
    m_algo_queries = 0;
    m_measurement_queries = 0;
}

void Matrix::read_row(int i, double *out) const
{
    if (!m_finalized) {
        std::fprintf(stderr, "matrix: read before finalize()\n");
        std::abort();
    }
    if (m_compact_mode) {
        const float *source = &m_compact[(std::size_t)i * m_cols];
        for (int j = 0; j < m_cols; ++j)
            out[j] = source[j];
        charge((std::uint64_t)m_cols);
        return;
    }
    const double *source = &m_row_major[(std::size_t)i * m_cols];
    for (int j = 0; j < m_cols; j++)
        out[j] = source[j];
    charge((std::uint64_t)m_cols);
}

void Matrix::read_column(int j, double *out) const
{
    if (!m_finalized) {
        std::fprintf(stderr, "matrix: read before finalize()\n");
        std::abort();
    }

    if (m_compact_mode) {
        for (int i = 0; i < m_rows; ++i)
            out[i] = m_compact[(std::size_t)i * m_cols + j];
        charge((std::uint64_t)m_rows);
        return;
    }
    // The double-precision representation stores a transposed copy.
    // Storage layout changes neither the returned entries nor query charges.
    for (int i = 0; i < m_rows; i++)
        out[i] = m_column_major[(std::size_t)j * m_rows + i];

    charge((std::uint64_t)m_rows);
}
