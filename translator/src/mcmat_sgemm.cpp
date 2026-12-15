// MCM Auto Translator - minimal single-threaded SGEMM for Marian's float matrix products.
//
// The Firefox Translations models are 8-bit quantised: every affine/dot layer runs through intgemm.
// The only float matrix product left at inference time is the batched dot product inside
// attention (small matrices), so a full BLAS (OpenBLAS / MKL) is not needed. This file provides
// the one routine Marian calls: C = alpha * op(A) * op(B) + beta * C, row-major, like cblas_sgemm.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
#include <cstddef>
#include <cstring>
#include <immintrin.h>
#include <vector>

namespace {

// y[0..n) += a * x[0..n)
inline void axpy(float a, const float* x, float* y, int n) {
  int i = 0;
#if defined(__AVX2__)
  const __m256 va = _mm256_set1_ps(a);
  for(; i + 8 <= n; i += 8)
    _mm256_storeu_ps(y + i, _mm256_fmadd_ps(va, _mm256_loadu_ps(x + i), _mm256_loadu_ps(y + i)));
#else
  const __m128 va = _mm_set1_ps(a);
  for(; i + 4 <= n; i += 4)
    _mm_storeu_ps(y + i, _mm_add_ps(_mm_loadu_ps(y + i), _mm_mul_ps(va, _mm_loadu_ps(x + i))));
#endif
  for(; i < n; ++i)
    y[i] += a * x[i];
}

inline float dot(const float* x, const float* y, int n) {
  int i = 0;
  float sum = 0.f;
#if defined(__AVX2__)
  __m256 acc0 = _mm256_setzero_ps(), acc1 = _mm256_setzero_ps();
  for(; i + 16 <= n; i += 16) {
    acc0 = _mm256_fmadd_ps(_mm256_loadu_ps(x + i), _mm256_loadu_ps(y + i), acc0);
    acc1 = _mm256_fmadd_ps(_mm256_loadu_ps(x + i + 8), _mm256_loadu_ps(y + i + 8), acc1);
  }
  for(; i + 8 <= n; i += 8)
    acc0 = _mm256_fmadd_ps(_mm256_loadu_ps(x + i), _mm256_loadu_ps(y + i), acc0);
  acc0 = _mm256_add_ps(acc0, acc1);
  __m128 s = _mm_add_ps(_mm256_castps256_ps128(acc0), _mm256_extractf128_ps(acc0, 1));
#else
  __m128 s = _mm_setzero_ps();
  for(; i + 4 <= n; i += 4)
    s = _mm_add_ps(s, _mm_mul_ps(_mm_loadu_ps(x + i), _mm_loadu_ps(y + i)));
#endif
  s = _mm_add_ps(s, _mm_movehl_ps(s, s));
  s = _mm_add_ss(s, _mm_shuffle_ps(s, s, 1));
  sum = _mm_cvtss_f32(s);
  for(; i < n; ++i)
    sum += x[i] * y[i];
  return sum;
}

}  // namespace

// op(A) is M x K, op(B) is K x N, C is M x N. Row-major storage, lda/ldb/ldc are row strides.
extern "C" void mcmat_sgemm(int transA, int transB, int M, int N, int K, float alpha, const float* A, int lda,
                            const float* B, int ldb, float beta, float* C, int ldc) {
  if(M <= 0 || N <= 0)
    return;

  // C = beta * C (never read C when beta == 0: it may be uninitialised)
  for(int i = 0; i < M; ++i) {
    float* c = C + (size_t)i * ldc;
    if(beta == 0.f) {
      std::memset(c, 0, sizeof(float) * (size_t)N);
    } else if(beta != 1.f) {
      for(int j = 0; j < N; ++j)
        c[j] *= beta;
    }
  }
  if(K <= 0 || alpha == 0.f)
    return;

  if(!transB) {
    // Rows of B are contiguous: C[i,:] += alpha * a(i,k) * B[k,:]
    for(int i = 0; i < M; ++i) {
      float* c = C + (size_t)i * ldc;
      for(int k = 0; k < K; ++k) {
        const float a = transA ? A[(size_t)k * lda + i] : A[(size_t)i * lda + k];
        if(a != 0.f)
          axpy(alpha * a, B + (size_t)k * ldb, c, N);
      }
    }
  } else if(!transA) {
    // op(B)(k,j) = B[j,k]: C[i,j] += alpha * dot(A[i,:], B[j,:]), both contiguous over k
    for(int i = 0; i < M; ++i) {
      const float* a = A + (size_t)i * lda;
      float* c = C + (size_t)i * ldc;
      for(int j = 0; j < N; ++j)
        c[j] += alpha * dot(a, B + (size_t)j * ldb, K);
    }
  } else {
    // Both transposed (rare): gather the strided column of A once per row of C.
    std::vector<float> col((size_t)K);
    for(int i = 0; i < M; ++i) {
      for(int k = 0; k < K; ++k)
        col[k] = A[(size_t)k * lda + i];
      float* c = C + (size_t)i * ldc;
      for(int j = 0; j < N; ++j)
        c[j] += alpha * dot(col.data(), B + (size_t)j * ldb, K);
    }
  }
}
