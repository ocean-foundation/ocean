# Ocean Cross-Language Benchmarks

Single-core runtime benchmarks comparing **Ocean v0.9.2** (`-O1`), **Ocean v0.9.3** (`-O1` default and `-O2`), **C** (`clang -O2`), **C++** (`clang++ -O2 -std=c++20`), and **Rust** (`rustc -C opt-level=2`) across 8 algorithmic workloads in both **idiomatic** and **super-optimized** forms.

## Methodology

- **Execution**: 1 warmup run (verifying exact stdout match against the C reference binary) followed by **20 timed trials** pinned to P-core 0 (`taskset -c 0`) to eliminate P-core/E-core scheduling variance. Reported values are **medians in milliseconds** (lower is better).
- **Compilation**:
  - Ocean v0.9.2: `ocean build` (default `-O1`)
  - Ocean v0.9.3 `-O1`: `ocean build` (default `-O1`)
  - Ocean v0.9.3 `-O2`: `OCEAN_OPT=2 ocean build`
  - C: `clang -O2 -lm`
  - C++: `clang++ -O2 -std=c++20`
  - Rust: `rustc -C opt-level=2`
  - (`03_nbody` super-optimized Ocean uses `-ldflags "-l m"` for `extern func sqrt`.)

## Environment & Tool Versions

| Component | Specification |
| :--- | :--- |
| **CPU** | 13th Gen Intel Core i5-13600K (14 cores: 6 P-cores + 8 E-cores, 20 threads) |
| **Caches** | L1d 544 KiB (14 instances), L2 20 MiB (8 instances), L3 24 MiB (shared) |
| **RAM** | 32 GiB (31 GiB usable) |
| **OS / Kernel** | Moha Linux — Linux `7.3.7-arch1-1` (`x86_64`) |
| **Ocean v0.9.2** | `v0.9.2` (commit `98af928`) |
| **Ocean v0.9.3** | `perf/inline-array-accessors` (commit `fb989f1`) + `ocean-src` `perf/block-quicksort` (commit `3a4b549`) |
| **Clang / Clang++** | `clang version 23.1.5` (LLVM `23.1.5`) |
| **Rust** | `rustc 1.100.1 (20ddd0171 2026-11-25)` |

## Idiomatic Benchmarks

![Idiomatic Benchmarks](docs/benchmarks/idiomatic.svg)

| Benchmark | Ocean v0.9.2 `-O1` | **Ocean v0.9.3 `-O1`** | **Ocean v0.9.3 `-O2`** | C `-O2` | C++ `-O2` | Rust `-O2` | `-O1` vs v0.9.2 |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **01_sieve** | 66.05 ms | **40.59 ms** | **41.53 ms** | 39.19 ms | 40.71 ms | 43.25 ms | 1.63× |
| **02_matmul** | 258.21 ms | **34.26 ms** | **18.86 ms** | 131.54 ms | 66.39 ms | 89.62 ms | 7.54× |
| **03_nbody** | 89.36 ms | **22.25 ms** | **20.12 ms** | 19.38 ms | 20.04 ms | 22.84 ms | 4.02× |
| **04_mandelbrot** | 92.26 ms | **92.32 ms** | **92.26 ms** | 91.48 ms | 98.72 ms | 93.48 ms | 1.00× |
| **05_sort** | 61.85 ms | **26.97 ms** | **28.02 ms** | 89.17 ms | 50.40 ms | 17.80 ms | 2.29× |
| **06_wordfreq** | 53.12 ms | **11.54 ms** | **11.30 ms** | 6.06 ms | 12.68 ms | 14.35 ms | 4.60× |
| **07_dijkstra** | 58.14 ms | **25.47 ms** | **24.28 ms** | 23.16 ms | 26.00 ms | 23.80 ms | 2.28× |
| **08_sha256** | 116.89 ms | **85.51 ms** | **76.82 ms** | 84.05 ms | 88.01 ms | 86.07 ms | 1.37× |
| **GeoMean** | **86.52 ms** | **34.35 ms** | **31.03 ms** | **41.96 ms** | **40.89 ms** | **37.98 ms** | **2.52×** |

## Super-Optimized Benchmarks

![Super-Optimized Benchmarks](docs/benchmarks/optimized.svg)

| Benchmark | Ocean v0.9.2 `-O1` | **Ocean v0.9.3 `-O1`** | **Ocean v0.9.3 `-O2`** | C `-O2` | C++ `-O2` | Rust `-O2` | `-O1` vs v0.9.2 |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **01_sieve** | 11.73 ms | **11.83 ms** | **11.65 ms** | 11.76 ms | 11.97 ms | 11.68 ms | 0.99× |
| **02_matmul** | 33.48 ms | **33.31 ms** | **42.72 ms** | 42.64 ms | 42.96 ms | 42.75 ms | 1.01× |
| **03_nbody** | 24.59 ms | **25.00 ms** | **24.34 ms** | 22.23 ms | 22.59 ms | 24.73 ms | 0.98× |
| **04_mandelbrot** | 16.12 ms | **16.10 ms** | **16.15 ms** | 15.93 ms | 16.31 ms | 15.96 ms | 1.00× |
| **05_sort** | 16.36 ms | **16.51 ms** | **14.78 ms** | 13.54 ms | 14.28 ms | 14.99 ms | 0.99× |
| **06_wordfreq** | 6.17 ms | **4.35 ms** | **4.32 ms** | 4.35 ms | 4.56 ms | 4.28 ms | 1.42× |
| **07_dijkstra** | 9.23 ms | **11.70 ms** | **9.64 ms** | 11.08 ms | 13.43 ms | 11.03 ms | 0.79× |
| **08_sha256** | 80.20 ms | **77.21 ms** | **72.43 ms** | 72.53 ms | 70.41 ms | 75.88 ms | 1.04× |
| **GeoMean** | **18.12 ms** | **17.85 ms** | **17.48 ms** | **17.40 ms** | **18.13 ms** | **17.91 ms** | **1.02×** |

## Benchmark Programs

All 8 benchmark programs in both idiomatic and super-optimized forms (Ocean, C, C++, and Rust).

### `01_sieve`

<details>
<summary>Ocean (Idiomatic)</summary>

```ocean
package main;
import "io";

func main() {
    n := 20000000;
    size := n + 1;
    isComposite := [size]bool;
    isComposite[0] = true;
    isComposite[1] = true;

    for (p := 2; p * p <= n; p++) {
        if (!isComposite[p]) {
            for (m := p * p; m <= n; m += p) {
                isComposite[m] = true;
            }
        }
    }

    count := 0;
    for (i := 2; i <= n; i++) {
        if (!isComposite[i]) {
            count++;
        }
    }
    io.Println(count).unwrap();
}
```

</details>

<details>
<summary>Ocean (Super-Optimized)</summary>

```ocean
package main;
import "io";

extern *void malloc(uint size);
extern *void memset(*void ptr, i32 val, uint size);
extern void free(*void ptr);

func popcount64(x uint) int {
    x = x - ((x >> 1) & 6148914691236517205);
    x = (x & 3689348814741910323) + ((x >> 2) & 3689348814741910323);
    x = (x + (x >> 4)) & 1085102592571150095;
    return ((x * 72340172838076673) >> 56)->int;
}

func main() {
    n := 20000000;
    limit := 4473; // > sqrt(20_000_000)

    smallMem := extern.malloc((limit + 1)->uint);
    small := smallMem->(buffer<u8>);
    extern.memset(smallMem, 0, (limit + 1)->uint);

    primesMem := extern.malloc(8192);
    primes := primesMem->(buffer<int>);
    nextMem := extern.malloc(8192);
    nextIdx := nextMem->(buffer<int>);
    numPrimes := 0;

    for (p := 3; p <= limit; p += 2) {
        if (small[p] == 0) {
            primes[numPrimes] = p;
            nextIdx[numPrimes] = (p * p - 3) >> 1;
            numPrimes++;
            for (m := p * p; m <= limit; m += p * 2) {
                small[m] = 1;
            }
        }
    }
    extern.free(smallMem);

    // Odd numbers >= 3 are indexed by idx = (val - 3) / 2
    maxIdx := (n - 3) >> 1; // inclusive
    segWords := 4096;       // 32 KiB L1 cache segment
    segBits := segWords * 64;
    segBytes := segWords * 8;

    segMem := extern.malloc(segBytes->uint);
    seg := segMem->(buffer<uint>);
    segBytesBuf := segMem->(buffer<u8>);

    count := 1; // prime 2
    for (low := 0; low <= maxIdx; low += segBits) {
        high := low + segBits - 1;
        if (high > maxIdx) {
            high = maxIdx;
        }
        segLen := high - low + 1;
        wordsUsed := (segLen + 63) >> 6;
        extern.memset(segMem, 0, (wordsUsed * 8)->uint);

        for (i := 0; i < numPrimes; i++) {
            p := primes[i];
            j := nextIdx[i] - low;
            for (; j < segLen; j += p) {
                segBytesBuf[j >> 3] = segBytesBuf[j >> 3] | ((1->u8) << ((j & 7)->u8));
            }
            nextIdx[i] = j + low;
        }

        // Mask off unused tail bits in last word
        rem := segLen & 63;
        if (rem != 0) {
            seg[wordsUsed - 1] = seg[wordsUsed - 1] | ((18446744073709551615) << (rem->uint));
        }

        composites := 0;
        for (w := 0; w < wordsUsed; w++) {
            composites += popcount64(seg[w]);
        }
        count += wordsUsed * 64 - composites;
    }

    extern.free(segMem);
    extern.free(primesMem);
    extern.free(nextMem);
    io.Println(count).unwrap();
}
```

</details>

<details>
<summary>C (Idiomatic)</summary>

```c
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    const int n = 20000000;
    bool *is_composite = calloc((size_t)(n + 1), sizeof(bool));
    if (!is_composite) return 1;
    is_composite[0] = true;
    is_composite[1] = true;

    for (int p = 2; (long long)p * p <= n; p++) {
        if (!is_composite[p]) {
            for (int m = p * p; m <= n; m += p) {
                is_composite[m] = true;
            }
        }
    }

    int count = 0;
    for (int i = 2; i <= n; i++) {
        if (!is_composite[i]) {
            count++;
        }
    }
    free(is_composite);
    printf("%d\n", count);
    return 0;
}
```

</details>

<details>
<summary>C (Super-Optimized)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    const int64_t n = 20000000;
    const int64_t limit = 4473;

    uint8_t *small = calloc((size_t)(limit + 1), 1);
    int64_t primes[1024];
    int64_t next_idx[1024];
    int num_primes = 0;

    for (int64_t p = 3; p <= limit; p += 2) {
        if (!small[p]) {
            primes[num_primes] = p;
            next_idx[num_primes] = (p * p - 3) >> 1;
            num_primes++;
            for (int64_t m = p * p; m <= limit; m += p * 2) {
                small[m] = 1;
            }
        }
    }
    free(small);

    const int64_t max_idx = (n - 3) >> 1;
    const int64_t seg_words = 4096;
    const int64_t seg_bits = seg_words * 64;

    uint64_t *seg = malloc((size_t)(seg_words * 8));
    uint8_t *seg_bytes = (uint8_t *)seg;

    int64_t count = 1; // prime 2
    for (int64_t low = 0; low <= max_idx; low += seg_bits) {
        int64_t high = low + seg_bits - 1;
        if (high > max_idx) high = max_idx;
        int64_t seg_len = high - low + 1;
        int64_t words_used = (seg_len + 63) >> 6;
        memset(seg, 0, (size_t)(words_used * 8));

        for (int i = 0; i < num_primes; i++) {
            int64_t p = primes[i];
            int64_t j = next_idx[i] - low;
            for (; j < seg_len; j += p) {
                seg_bytes[j >> 3] |= (uint8_t)(1u << (j & 7));
            }
            next_idx[i] = j + low;
        }

        int64_t rem = seg_len & 63;
        if (rem != 0) {
            seg[words_used - 1] |= (~0ULL << rem);
        }

        int64_t composites = 0;
        for (int64_t w = 0; w < words_used; w++) {
            composites += __builtin_popcountll(seg[w]);
        }
        count += words_used * 64 - composites;
    }

    free(seg);
    printf("%lld\n", (long long)count);
    return 0;
}
```

</details>

<details>
<summary>C++ (Idiomatic)</summary>

```cpp
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    constexpr int n = 20000000;
    std::vector<uint8_t> is_composite(n + 1, 0);
    is_composite[0] = 1;
    is_composite[1] = 1;

    for (int p = 2; static_cast<int64_t>(p) * p <= n; ++p) {
        if (!is_composite[p]) {
            for (int m = p * p; m <= n; m += p) {
                is_composite[m] = 1;
            }
        }
    }

    int count = 0;
    for (int i = 2; i <= n; ++i) {
        if (!is_composite[i]) {
            ++count;
        }
    }
    std::cout << count << '\n';
    return 0;
}
```

</details>

<details>
<summary>C++ (Super-Optimized)</summary>

```cpp
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

int main() {
    constexpr int64_t n = 20000000;
    constexpr int64_t limit = 4473;

    uint8_t small[limit + 1]{};
    int64_t primes[1024];
    int64_t next_idx[1024];
    int num_primes = 0;

    for (int64_t p = 3; p <= limit; p += 2) {
        if (!small[p]) {
            primes[num_primes] = p;
            next_idx[num_primes] = (p * p - 3) >> 1;
            ++num_primes;
            for (int64_t m = p * p; m <= limit; m += p * 2) {
                small[m] = 1;
            }
        }
    }

    constexpr int64_t max_idx = (n - 3) >> 1;
    constexpr int64_t seg_words = 4096;
    constexpr int64_t seg_bits = seg_words * 64;

    alignas(64) uint64_t seg[seg_words];
    auto *seg_bytes = reinterpret_cast<uint8_t *>(seg);

    int64_t count = 1; // prime 2
    for (int64_t low = 0; low <= max_idx; low += seg_bits) {
        int64_t high = low + seg_bits - 1;
        if (high > max_idx) high = max_idx;
        int64_t seg_len = high - low + 1;
        int64_t words_used = (seg_len + 63) >> 6;
        std::memset(seg, 0, static_cast<size_t>(words_used * 8));

        for (int i = 0; i < num_primes; ++i) {
            int64_t p = primes[i];
            int64_t j = next_idx[i] - low;
            for (; j < seg_len; j += p) {
                seg_bytes[j >> 3] |= static_cast<uint8_t>(1u << (j & 7));
            }
            next_idx[i] = j + low;
        }

        int64_t rem = seg_len & 63;
        if (rem != 0) {
            seg[words_used - 1] |= (~0ULL << rem);
        }

        int64_t composites = 0;
        for (int64_t w = 0; w < words_used; ++w) {
            composites += std::popcount(seg[w]);
        }
        count += words_used * 64 - composites;
    }

    std::printf("%lld\n", static_cast<long long>(count));
    return 0;
}
```

</details>

<details>
<summary>Rust (Idiomatic)</summary>

```rust
fn main() {
    let n: usize = 20_000_000;
    let mut is_composite = vec![false; n + 1];
    is_composite[0] = true;
    is_composite[1] = true;

    let mut p = 2;
    while p * p <= n {
        if !is_composite[p] {
            let mut m = p * p;
            while m <= n {
                is_composite[m] = true;
                m += p;
            }
        }
        p += 1;
    }

    let count = is_composite.iter().filter(|&&c| !c).count();
    println!("{}", count);
}
```

</details>

<details>
<summary>Rust (Super-Optimized)</summary>

```rust
fn main() {
    let n: usize = 20_000_000;
    let limit: usize = 4473;

    let mut small = vec![0u8; limit + 1];
    let mut primes = Vec::with_capacity(1024);
    let mut next_idx = Vec::with_capacity(1024);

    let mut p = 3;
    while p <= limit {
        if small[p] == 0 {
            primes.push(p);
            next_idx.push((p * p - 3) >> 1);
            let mut m = p * p;
            while m <= limit {
                small[m] = 1;
                m += p * 2;
            }
        }
        p += 2;
    }

    let max_idx = (n - 3) >> 1;
    const SEG_WORDS: usize = 4096;
    const SEG_BITS: usize = SEG_WORDS * 64;

    let mut seg = [0u64; SEG_WORDS];
    let mut count: usize = 1; // prime 2
    let mut low = 0;

    while low <= max_idx {
        let high = (low + SEG_BITS - 1).min(max_idx);
        let seg_len = high - low + 1;
        let words_used = (seg_len + 63) >> 6;
        seg[..words_used].fill(0);

        let seg_bytes = seg.as_mut_ptr() as *mut u8;
        unsafe {
            for i in 0..primes.len() {
                let pr = *primes.get_unchecked(i);
                let mut j = *next_idx.get_unchecked(i) - low;
                while j < seg_len {
                    *seg_bytes.add(j >> 3) |= 1u8 << (j & 7);
                    j += pr;
                }
                *next_idx.get_unchecked_mut(i) = j + low;
            }
        }

        let rem = seg_len & 63;
        if rem != 0 {
            seg[words_used - 1] |= !0u64 << rem;
        }

        let mut composites: usize = 0;
        for &w in &seg[..words_used] {
            composites += w.count_ones() as usize;
        }
        count += words_used * 64 - composites;
        low += SEG_BITS;
    }

    println!("{}", count);
}
```

</details>

### `02_matmul`

<details>
<summary>Ocean (Idiomatic)</summary>

```ocean
package main;
import "io";
import "math";

func main() {
    n := 512;
    total := n * n;
    a := [total]float;
    b := [total]float;
    c := [total]float;

    for (i := 0; i < n; i++) {
        for (j := 0; j < n; j++) {
            a[i * n + j] = (((i * 131 + j * 17) % 100)->float) * 0.01;
            b[i * n + j] = (((i * 29 + j * 113) % 100)->float) * 0.01;
        }
    }

    for (i := 0; i < n; i++) {
        for (j := 0; j < n; j++) {
            sum := 0.0;
            for (k := 0; k < n; k++) {
                sum += a[i * n + k] * b[k * n + j];
            }
            c[i * n + j] = sum;
        }
    }

    checksum := 0.0;
    for (i := 0; i < n; i++) {
        checksum += c[i * n + i] + c[i * n + (n - 1 - i)];
    }
    io.Println(math.Round(checksum * 100.0)->int).unwrap();
}
```

</details>

<details>
<summary>Ocean (Super-Optimized)</summary>

```ocean
package main;
import "io";
import "math";

extern *void calloc(uint count, uint size);
extern void free(*void ptr);

func main() {
    n := 512;
    total := n * n;

    aMem := extern.calloc(total->uint, 8);
    bMem := extern.calloc(total->uint, 8);
    cMem := extern.calloc(total->uint, 8);
    a := aMem->(buffer<float>);
    b := bMem->(buffer<float>);
    c := cMem->(buffer<float>);

    for (i := 0; i < n; i++) {
        row := i * n;
        for (j := 0; j < n; j++) {
            a[row + j] = (((i * 131 + j * 17) % 100)->float) * 0.01;
            b[row + j] = (((i * 29 + j * 113) % 100)->float) * 0.01;
        }
    }

    block := 64;
    for (ii := 0; ii < n; ii += block) {
        for (kk := 0; kk < n; kk += block) {
            for (jj := 0; jj < n; jj += block) {
                iEnd := ii + block;
                kEnd := kk + block;
                jEnd := jj + block;
                for (i := ii; i < iEnd; i++) {
                    cRow := i * n;
                    aRow := i * n;
                    for (k := kk; k < kEnd; k++) {
                        aik := a[aRow + k];
                        bRow := k * n;
                        for (j := jj; j < jEnd; j += 4) {
                            c[cRow + j] += aik * b[bRow + j];
                            c[cRow + j + 1] += aik * b[bRow + j + 1];
                            c[cRow + j + 2] += aik * b[bRow + j + 2];
                            c[cRow + j + 3] += aik * b[bRow + j + 3];
                        }
                    }
                }
            }
        }
    }

    checksum := 0.0;
    for (i := 0; i < n; i++) {
        checksum += c[i * n + i] + c[i * n + (n - 1 - i)];
    }

    extern.free(aMem);
    extern.free(bMem);
    extern.free(cMem);
    io.Println(math.Round(checksum * 100.0)->int).unwrap();
}
```

</details>

<details>
<summary>C (Idiomatic)</summary>

```c
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    const int n = 512;
    double *a = malloc((size_t)n * n * sizeof(double));
    double *b = malloc((size_t)n * n * sizeof(double));
    double *c = calloc((size_t)n * n, sizeof(double));
    if (!a || !b || !c) return 1;

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            a[i * n + j] = (double)((i * 131 + j * 17) % 100) * 0.01;
            b[i * n + j] = (double)((i * 29 + j * 113) % 100) * 0.01;
        }
    }

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            double sum = 0.0;
            for (int k = 0; k < n; k++) {
                sum += a[i * n + k] * b[k * n + j];
            }
            c[i * n + j] = sum;
        }
    }

    double checksum = 0.0;
    for (int i = 0; i < n; i++) {
        checksum += c[i * n + i] + c[i * n + (n - 1 - i)];
    }

    free(a);
    free(b);
    free(c);
    printf("%lld\n", (long long)llround(checksum * 100.0));
    return 0;
}
```

</details>

<details>
<summary>C (Super-Optimized)</summary>

```c
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static void matmul_tiled(const double *restrict a, const double *restrict b,
                         double *restrict c, int n) {
    const int block = 64;
    for (int ii = 0; ii < n; ii += block) {
        for (int kk = 0; kk < n; kk += block) {
            for (int jj = 0; jj < n; jj += block) {
                int i_end = ii + block;
                int k_end = kk + block;
                int j_end = jj + block;
                for (int i = ii; i < i_end; i++) {
                    double *restrict c_row = c + (size_t)i * n;
                    const double *restrict a_row = a + (size_t)i * n;
                    for (int k = kk; k < k_end; k++) {
                        double aik = a_row[k];
                        const double *restrict b_row = b + (size_t)k * n;
                        for (int j = jj; j < j_end; j += 4) {
                            c_row[j]     += aik * b_row[j];
                            c_row[j + 1] += aik * b_row[j + 1];
                            c_row[j + 2] += aik * b_row[j + 2];
                            c_row[j + 3] += aik * b_row[j + 3];
                        }
                    }
                }
            }
        }
    }
}

int main(void) {
    const int n = 512;
    double *a = aligned_alloc(64, (size_t)n * n * sizeof(double));
    double *b = aligned_alloc(64, (size_t)n * n * sizeof(double));
    double *c = aligned_alloc(64, (size_t)n * n * sizeof(double));
    if (!a || !b || !c) return 1;

    for (int i = 0; i < n; i++) {
        for (int j = 0; j < n; j++) {
            a[i * n + j] = (double)((i * 131 + j * 17) % 100) * 0.01;
            b[i * n + j] = (double)((i * 29 + j * 113) % 100) * 0.01;
            c[i * n + j] = 0.0;
        }
    }

    matmul_tiled(a, b, c, n);

    double checksum = 0.0;
    for (int i = 0; i < n; i++) {
        checksum += c[i * n + i] + c[i * n + (n - 1 - i)];
    }

    free(a);
    free(b);
    free(c);
    printf("%lld\n", (long long)llround(checksum * 100.0));
    return 0;
}
```

</details>

<details>
<summary>C++ (Idiomatic)</summary>

```cpp
#include <cmath>
#include <iostream>
#include <vector>

int main() {
    constexpr int n = 512;
    std::vector<std::vector<double>> a(n, std::vector<double>(n));
    std::vector<std::vector<double>> b(n, std::vector<double>(n));
    std::vector<std::vector<double>> c(n, std::vector<double>(n, 0.0));

    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            a[i][j] = static_cast<double>((i * 131 + j * 17) % 100) * 0.01;
            b[i][j] = static_cast<double>((i * 29 + j * 113) % 100) * 0.01;
        }
    }

    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            double sum = 0.0;
            for (int k = 0; k < n; ++k) {
                sum += a[i][k] * b[k][j];
            }
            c[i][j] = sum;
        }
    }

    double checksum = 0.0;
    for (int i = 0; i < n; ++i) {
        checksum += c[i][i] + c[i][n - 1 - i];
    }
    std::cout << std::llround(checksum * 100.0) << '\n';
    return 0;
}
```

</details>

<details>
<summary>C++ (Super-Optimized)</summary>

```cpp
#include <cmath>
#include <cstdio>
#include <cstdlib>

static void matmul_tiled(const double *__restrict__ a,
                         const double *__restrict__ b,
                         double *__restrict__ c, int n) {
    constexpr int block = 64;
    for (int ii = 0; ii < n; ii += block) {
        for (int kk = 0; kk < n; kk += block) {
            for (int jj = 0; jj < n; jj += block) {
                const int i_end = ii + block;
                const int k_end = kk + block;
                const int j_end = jj + block;
                for (int i = ii; i < i_end; ++i) {
                    double *__restrict__ c_row = c + static_cast<size_t>(i) * n;
                    const double *__restrict__ a_row = a + static_cast<size_t>(i) * n;
                    for (int k = kk; k < k_end; ++k) {
                        const double aik = a_row[k];
                        const double *__restrict__ b_row = b + static_cast<size_t>(k) * n;
                        for (int j = jj; j < j_end; j += 4) {
                            c_row[j]     += aik * b_row[j];
                            c_row[j + 1] += aik * b_row[j + 1];
                            c_row[j + 2] += aik * b_row[j + 2];
                            c_row[j + 3] += aik * b_row[j + 3];
                        }
                    }
                }
            }
        }
    }
}

int main() {
    constexpr int n = 512;
    auto *a = static_cast<double *>(std::aligned_alloc(64, static_cast<size_t>(n) * n * sizeof(double)));
    auto *b = static_cast<double *>(std::aligned_alloc(64, static_cast<size_t>(n) * n * sizeof(double)));
    auto *c = static_cast<double *>(std::aligned_alloc(64, static_cast<size_t>(n) * n * sizeof(double)));

    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            a[i * n + j] = static_cast<double>((i * 131 + j * 17) % 100) * 0.01;
            b[i * n + j] = static_cast<double>((i * 29 + j * 113) % 100) * 0.01;
            c[i * n + j] = 0.0;
        }
    }

    matmul_tiled(a, b, c, n);

    double checksum = 0.0;
    for (int i = 0; i < n; ++i) {
        checksum += c[i * n + i] + c[i * n + (n - 1 - i)];
    }

    std::free(a);
    std::free(b);
    std::free(c);
    std::printf("%lld\n", std::llround(checksum * 100.0));
    return 0;
}
```

</details>

<details>
<summary>Rust (Idiomatic)</summary>

```rust
fn main() {
    let n: usize = 512;
    let mut a = vec![vec![0.0f64; n]; n];
    let mut b = vec![vec![0.0f64; n]; n];
    let mut c = vec![vec![0.0f64; n]; n];

    for i in 0..n {
        for j in 0..n {
            a[i][j] = ((i * 131 + j * 17) % 100) as f64 * 0.01;
            b[i][j] = ((i * 29 + j * 113) % 100) as f64 * 0.01;
        }
    }

    for i in 0..n {
        for j in 0..n {
            let mut sum = 0.0f64;
            for k in 0..n {
                sum += a[i][k] * b[k][j];
            }
            c[i][j] = sum;
        }
    }

    let mut checksum = 0.0f64;
    for i in 0..n {
        checksum += c[i][i] + c[i][n - 1 - i];
    }
    println!("{}", (checksum * 100.0).round() as i64);
}
```

</details>

<details>
<summary>Rust (Super-Optimized)</summary>

```rust
fn matmul_tiled(a: &[f64], b: &[f64], c: &mut [f64], n: usize) {
    const BLOCK: usize = 64;
    let mut ii = 0;
    while ii < n {
        let mut kk = 0;
        while kk < n {
            let mut jj = 0;
            while jj < n {
                let i_end = ii + BLOCK;
                let k_end = kk + BLOCK;
                let j_end = jj + BLOCK;
                for i in ii..i_end {
                    let c_row = &mut c[i * n..i * n + n];
                    let a_row = &a[i * n..i * n + n];
                    for k in kk..k_end {
                        let aik = unsafe { *a_row.get_unchecked(k) };
                        let b_row = &b[k * n..k * n + n];
                        let mut j = jj;
                        while j < j_end {
                            unsafe {
                                *c_row.get_unchecked_mut(j) += aik * *b_row.get_unchecked(j);
                                *c_row.get_unchecked_mut(j + 1) += aik * *b_row.get_unchecked(j + 1);
                                *c_row.get_unchecked_mut(j + 2) += aik * *b_row.get_unchecked(j + 2);
                                *c_row.get_unchecked_mut(j + 3) += aik * *b_row.get_unchecked(j + 3);
                            }
                            j += 4;
                        }
                    }
                }
                jj += BLOCK;
            }
            kk += BLOCK;
        }
        ii += BLOCK;
    }
}

fn main() {
    let n: usize = 512;
    let mut a = vec![0.0f64; n * n];
    let mut b = vec![0.0f64; n * n];
    let mut c = vec![0.0f64; n * n];

    for i in 0..n {
        for j in 0..n {
            a[i * n + j] = ((i * 131 + j * 17) % 100) as f64 * 0.01;
            b[i * n + j] = ((i * 29 + j * 113) % 100) as f64 * 0.01;
        }
    }

    matmul_tiled(&a, &b, &mut c, n);

    let mut checksum = 0.0f64;
    for i in 0..n {
        checksum += c[i * n + i] + c[i * n + (n - 1 - i)];
    }
    println!("{}", (checksum * 100.0).round() as i64);
}
```

</details>

### `03_nbody`

<details>
<summary>Ocean (Idiomatic)</summary>

```ocean
package main;
import "io";
import "math";

struct Body {
    x, y, z float;
    vx, vy, vz float;
    mass float;
}

func energy(bodies *[]Body) float {
    e := 0.0;
    n := len(*bodies);
    for (i := 0; i < n; i++) {
        bi := (*bodies)[i];
        e += 0.5 * bi.mass * (bi.vx * bi.vx + bi.vy * bi.vy + bi.vz * bi.vz);
        for (j := i + 1; j < n; j++) {
            bj := (*bodies)[j];
            dx := bi.x - bj.x;
            dy := bi.y - bj.y;
            dz := bi.z - bj.z;
            dist := math.Sqrt(dx * dx + dy * dy + dz * dz + 0.25);
            e -= (bi.mass * bj.mass) / dist;
        }
    }
    return e;
}

func main() {
    n := 128;
    steps := 1000;
    dt := 0.001;
    bodies := [n]Body;

    for (i := 0; i < n; i++) {
        bodies[i] = Body{
            x: (((i * 73 + 19) % 1000)->float) * 0.01 - 5.0,
            y: (((i * 41 + 53) % 1000)->float) * 0.01 - 5.0,
            z: (((i * 97 + 11) % 1000)->float) * 0.01 - 5.0,
            vx: (((i * 13 + 7) % 200)->float) * 0.001 - 0.1,
            vy: (((i * 29 + 3) % 200)->float) * 0.001 - 0.1,
            vz: (((i * 61 + 5) % 200)->float) * 0.001 - 0.1,
            mass: 0.5 + (((i * 37) % 100)->float) * 0.01,
        };
    }

    for (s := 0; s < steps; s++) {
        for (i := 0; i < n; i++) {
            for (j := i + 1; j < n; j++) {
                dx := bodies[i].x - bodies[j].x;
                dy := bodies[i].y - bodies[j].y;
                dz := bodies[i].z - bodies[j].z;
                d2 := dx * dx + dy * dy + dz * dz + 0.25;
                dist := math.Sqrt(d2);
                mag := dt / (d2 * dist);

                mi := bodies[i].mass;
                mj := bodies[j].mass;
                bodies[i].vx -= dx * mj * mag;
                bodies[i].vy -= dy * mj * mag;
                bodies[i].vz -= dz * mj * mag;
                bodies[j].vx += dx * mi * mag;
                bodies[j].vy += dy * mi * mag;
                bodies[j].vz += dz * mi * mag;
            }
        }
        for (i := 0; i < n; i++) {
            bodies[i].x += dt * bodies[i].vx;
            bodies[i].y += dt * bodies[i].vy;
            bodies[i].z += dt * bodies[i].vz;
        }
    }

    e := energy(&bodies);
    io.Println(math.Round(e * 1000.0)->int).unwrap();
}
```

</details>

<details>
<summary>Ocean (Super-Optimized)</summary>

```ocean
package main;
import "io";
import "math";

extern *void malloc(uint size);
extern void free(*void ptr);
extern float sqrt(float x);

func main() {
    n := 128;
    steps := 1000;
    dt := 0.001;

    mem := extern.malloc((n * 7 * 8)->uint);
    base := mem->(buffer<float>);
    x := base;
    y := (mem->int + n * 8)->(buffer<float>);
    z := (mem->int + n * 16)->(buffer<float>);
    vx := (mem->int + n * 24)->(buffer<float>);
    vy := (mem->int + n * 32)->(buffer<float>);
    vz := (mem->int + n * 40)->(buffer<float>);
    mass := (mem->int + n * 48)->(buffer<float>);

    for (i := 0; i < n; i++) {
        x[i] = (((i * 73 + 19) % 1000)->float) * 0.01 - 5.0;
        y[i] = (((i * 41 + 53) % 1000)->float) * 0.01 - 5.0;
        z[i] = (((i * 97 + 11) % 1000)->float) * 0.01 - 5.0;
        vx[i] = (((i * 13 + 7) % 200)->float) * 0.001 - 0.1;
        vy[i] = (((i * 29 + 3) % 200)->float) * 0.001 - 0.1;
        vz[i] = (((i * 61 + 5) % 200)->float) * 0.001 - 0.1;
        mass[i] = 0.5 + (((i * 37) % 100)->float) * 0.01;
    }

    for (s := 0; s < steps; s++) {
        for (i := 0; i < n; i++) {
            xi := x[i];
            yi := y[i];
            zi := z[i];
            vxi := vx[i];
            vyi := vy[i];
            vzi := vz[i];
            mi := mass[i];
            for (j := i + 1; j < n; j++) {
                dx := xi - x[j];
                dy := yi - y[j];
                dz := zi - z[j];
                d2 := dx * dx + dy * dy + dz * dz + 0.25;
                dist := extern.sqrt(d2);
                mag := dt / (d2 * dist);
                mjMag := mass[j] * mag;
                miMag := mi * mag;
                vxi -= dx * mjMag;
                vyi -= dy * mjMag;
                vzi -= dz * mjMag;
                vx[j] += dx * miMag;
                vy[j] += dy * miMag;
                vz[j] += dz * miMag;
            }
            vx[i] = vxi;
            vy[i] = vyi;
            vz[i] = vzi;
        }
        for (i := 0; i < n; i++) {
            x[i] += dt * vx[i];
            y[i] += dt * vy[i];
            z[i] += dt * vz[i];
        }
    }

    e := 0.0;
    for (i := 0; i < n; i++) {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
        for (j := i + 1; j < n; j++) {
            dx := x[i] - x[j];
            dy := y[i] - y[j];
            dz := z[i] - z[j];
            dist := extern.sqrt(dx * dx + dy * dy + dz * dz + 0.25);
            e -= (mass[i] * mass[j]) / dist;
        }
    }

    extern.free(mem);
    io.Println(math.Round(e * 1000.0)->int).unwrap();
}
```

</details>

<details>
<summary>C (Idiomatic)</summary>

```c
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    double x, y, z;
    double vx, vy, vz;
    double mass;
} Body;

static double energy(const Body *bodies, int n) {
    double e = 0.0;
    for (int i = 0; i < n; i++) {
        e += 0.5 * bodies[i].mass *
             (bodies[i].vx * bodies[i].vx + bodies[i].vy * bodies[i].vy + bodies[i].vz * bodies[i].vz);
        for (int j = i + 1; j < n; j++) {
            double dx = bodies[i].x - bodies[j].x;
            double dy = bodies[i].y - bodies[j].y;
            double dz = bodies[i].z - bodies[j].z;
            double dist = sqrt(dx * dx + dy * dy + dz * dz + 0.25);
            e -= (bodies[i].mass * bodies[j].mass) / dist;
        }
    }
    return e;
}

int main(void) {
    const int n = 128;
    const int steps = 1000;
    const double dt = 0.001;
    Body *bodies = malloc((size_t)n * sizeof(Body));
    if (!bodies) return 1;

    for (int i = 0; i < n; i++) {
        bodies[i].x = (double)((i * 73 + 19) % 1000) * 0.01 - 5.0;
        bodies[i].y = (double)((i * 41 + 53) % 1000) * 0.01 - 5.0;
        bodies[i].z = (double)((i * 97 + 11) % 1000) * 0.01 - 5.0;
        bodies[i].vx = (double)((i * 13 + 7) % 200) * 0.001 - 0.1;
        bodies[i].vy = (double)((i * 29 + 3) % 200) * 0.001 - 0.1;
        bodies[i].vz = (double)((i * 61 + 5) % 200) * 0.001 - 0.1;
        bodies[i].mass = 0.5 + (double)((i * 37) % 100) * 0.01;
    }

    for (int s = 0; s < steps; s++) {
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                double dx = bodies[i].x - bodies[j].x;
                double dy = bodies[i].y - bodies[j].y;
                double dz = bodies[i].z - bodies[j].z;
                double d2 = dx * dx + dy * dy + dz * dz + 0.25;
                double dist = sqrt(d2);
                double mag = dt / (d2 * dist);

                double mi = bodies[i].mass;
                double mj = bodies[j].mass;
                bodies[i].vx -= dx * mj * mag;
                bodies[i].vy -= dy * mj * mag;
                bodies[i].vz -= dz * mj * mag;
                bodies[j].vx += dx * mi * mag;
                bodies[j].vy += dy * mi * mag;
                bodies[j].vz += dz * mi * mag;
            }
        }
        for (int i = 0; i < n; i++) {
            bodies[i].x += dt * bodies[i].vx;
            bodies[i].y += dt * bodies[i].vy;
            bodies[i].z += dt * bodies[i].vz;
        }
    }

    double e = energy(bodies, n);
    free(bodies);
    printf("%lld\n", (long long)llround(e * 1000.0));
    return 0;
}
```

</details>

<details>
<summary>C (Super-Optimized)</summary>

```c
#include <math.h>
#include <stdalign.h>
#include <stdio.h>

#define N 128

static void step(double *restrict x, double *restrict y, double *restrict z,
                 double *restrict vx, double *restrict vy, double *restrict vz,
                 const double *restrict mass, double dt) {
    for (int i = 0; i < N; i++) {
        double xi = x[i], yi = y[i], zi = z[i];
        double vxi = vx[i], vyi = vy[i], vzi = vz[i];
        double mi = mass[i];
        for (int j = i + 1; j < N; j++) {
            double dx = xi - x[j];
            double dy = yi - y[j];
            double dz = zi - z[j];
            double d2 = dx * dx + dy * dy + dz * dz + 0.25;
            double dist = sqrt(d2);
            double mag = dt / (d2 * dist);
            double mj_mag = mass[j] * mag;
            double mi_mag = mi * mag;
            vxi -= dx * mj_mag;
            vyi -= dy * mj_mag;
            vzi -= dz * mj_mag;
            vx[j] += dx * mi_mag;
            vy[j] += dy * mi_mag;
            vz[j] += dz * mi_mag;
        }
        vx[i] = vxi;
        vy[i] = vyi;
        vz[i] = vzi;
    }
    for (int i = 0; i < N; i++) {
        x[i] += dt * vx[i];
        y[i] += dt * vy[i];
        z[i] += dt * vz[i];
    }
}

int main(void) {
    alignas(64) double x[N], y[N], z[N], vx[N], vy[N], vz[N], mass[N];
    const int steps = 1000;
    const double dt = 0.001;

    for (int i = 0; i < N; i++) {
        x[i] = (double)((i * 73 + 19) % 1000) * 0.01 - 5.0;
        y[i] = (double)((i * 41 + 53) % 1000) * 0.01 - 5.0;
        z[i] = (double)((i * 97 + 11) % 1000) * 0.01 - 5.0;
        vx[i] = (double)((i * 13 + 7) % 200) * 0.001 - 0.1;
        vy[i] = (double)((i * 29 + 3) % 200) * 0.001 - 0.1;
        vz[i] = (double)((i * 61 + 5) % 200) * 0.001 - 0.1;
        mass[i] = 0.5 + (double)((i * 37) % 100) * 0.01;
    }

    for (int s = 0; s < steps; s++) {
        step(x, y, z, vx, vy, vz, mass, dt);
    }

    double e = 0.0;
    for (int i = 0; i < N; i++) {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
        for (int j = i + 1; j < N; j++) {
            double dx = x[i] - x[j];
            double dy = y[i] - y[j];
            double dz = z[i] - z[j];
            double dist = sqrt(dx * dx + dy * dy + dz * dz + 0.25);
            e -= (mass[i] * mass[j]) / dist;
        }
    }

    printf("%lld\n", (long long)llround(e * 1000.0));
    return 0;
}
```

</details>

<details>
<summary>C++ (Idiomatic)</summary>

```cpp
#include <cmath>
#include <iostream>
#include <vector>

struct Body {
    double x, y, z;
    double vx, vy, vz;
    double mass;
};

static double energy(const std::vector<Body> &bodies) {
    double e = 0.0;
    const size_t n = bodies.size();
    for (size_t i = 0; i < n; ++i) {
        const auto &bi = bodies[i];
        e += 0.5 * bi.mass * (bi.vx * bi.vx + bi.vy * bi.vy + bi.vz * bi.vz);
        for (size_t j = i + 1; j < n; ++j) {
            const auto &bj = bodies[j];
            double dx = bi.x - bj.x;
            double dy = bi.y - bj.y;
            double dz = bi.z - bj.z;
            double dist = std::sqrt(dx * dx + dy * dy + dz * dz + 0.25);
            e -= (bi.mass * bj.mass) / dist;
        }
    }
    return e;
}

int main() {
    constexpr int n = 128;
    constexpr int steps = 1000;
    constexpr double dt = 0.001;
    std::vector<Body> bodies(n);

    for (int i = 0; i < n; ++i) {
        bodies[i] = Body{
            static_cast<double>((i * 73 + 19) % 1000) * 0.01 - 5.0,
            static_cast<double>((i * 41 + 53) % 1000) * 0.01 - 5.0,
            static_cast<double>((i * 97 + 11) % 1000) * 0.01 - 5.0,
            static_cast<double>((i * 13 + 7) % 200) * 0.001 - 0.1,
            static_cast<double>((i * 29 + 3) % 200) * 0.001 - 0.1,
            static_cast<double>((i * 61 + 5) % 200) * 0.001 - 0.1,
            0.5 + static_cast<double>((i * 37) % 100) * 0.01,
        };
    }

    for (int s = 0; s < steps; ++s) {
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                double dx = bodies[i].x - bodies[j].x;
                double dy = bodies[i].y - bodies[j].y;
                double dz = bodies[i].z - bodies[j].z;
                double d2 = dx * dx + dy * dy + dz * dz + 0.25;
                double dist = std::sqrt(d2);
                double mag = dt / (d2 * dist);

                double mi = bodies[i].mass;
                double mj = bodies[j].mass;
                bodies[i].vx -= dx * mj * mag;
                bodies[i].vy -= dy * mj * mag;
                bodies[i].vz -= dz * mj * mag;
                bodies[j].vx += dx * mi * mag;
                bodies[j].vy += dy * mi * mag;
                bodies[j].vz += dz * mi * mag;
            }
        }
        for (int i = 0; i < n; ++i) {
            bodies[i].x += dt * bodies[i].vx;
            bodies[i].y += dt * bodies[i].vy;
            bodies[i].z += dt * bodies[i].vz;
        }
    }

    std::cout << std::llround(energy(bodies) * 1000.0) << '\n';
    return 0;
}
```

</details>

<details>
<summary>C++ (Super-Optimized)</summary>

```cpp
#include <cmath>
#include <cstdio>

static constexpr int N = 128;

static void step(double *__restrict__ x, double *__restrict__ y, double *__restrict__ z,
                 double *__restrict__ vx, double *__restrict__ vy, double *__restrict__ vz,
                 const double *__restrict__ mass, double dt) {
    for (int i = 0; i < N; ++i) {
        double xi = x[i], yi = y[i], zi = z[i];
        double vxi = vx[i], vyi = vy[i], vzi = vz[i];
        double mi = mass[i];
        for (int j = i + 1; j < N; ++j) {
            double dx = xi - x[j];
            double dy = yi - y[j];
            double dz = zi - z[j];
            double d2 = dx * dx + dy * dy + dz * dz + 0.25;
            double dist = std::sqrt(d2);
            double mag = dt / (d2 * dist);
            double mj_mag = mass[j] * mag;
            double mi_mag = mi * mag;
            vxi -= dx * mj_mag;
            vyi -= dy * mj_mag;
            vzi -= dz * mj_mag;
            vx[j] += dx * mi_mag;
            vy[j] += dy * mi_mag;
            vz[j] += dz * mi_mag;
        }
        vx[i] = vxi;
        vy[i] = vyi;
        vz[i] = vzi;
    }
    for (int i = 0; i < N; ++i) {
        x[i] += dt * vx[i];
        y[i] += dt * vy[i];
        z[i] += dt * vz[i];
    }
}

int main() {
    alignas(64) double x[N], y[N], z[N], vx[N], vy[N], vz[N], mass[N];
    constexpr int steps = 1000;
    constexpr double dt = 0.001;

    for (int i = 0; i < N; ++i) {
        x[i] = static_cast<double>((i * 73 + 19) % 1000) * 0.01 - 5.0;
        y[i] = static_cast<double>((i * 41 + 53) % 1000) * 0.01 - 5.0;
        z[i] = static_cast<double>((i * 97 + 11) % 1000) * 0.01 - 5.0;
        vx[i] = static_cast<double>((i * 13 + 7) % 200) * 0.001 - 0.1;
        vy[i] = static_cast<double>((i * 29 + 3) % 200) * 0.001 - 0.1;
        vz[i] = static_cast<double>((i * 61 + 5) % 200) * 0.001 - 0.1;
        mass[i] = 0.5 + static_cast<double>((i * 37) % 100) * 0.01;
    }

    for (int s = 0; s < steps; ++s) {
        step(x, y, z, vx, vy, vz, mass, dt);
    }

    double e = 0.0;
    for (int i = 0; i < N; ++i) {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
        for (int j = i + 1; j < N; ++j) {
            double dx = x[i] - x[j];
            double dy = y[i] - y[j];
            double dz = z[i] - z[j];
            double dist = std::sqrt(dx * dx + dy * dy + dz * dz + 0.25);
            e -= (mass[i] * mass[j]) / dist;
        }
    }

    std::printf("%lld\n", std::llround(e * 1000.0));
    return 0;
}
```

</details>

<details>
<summary>Rust (Idiomatic)</summary>

```rust
struct Body {
    x: f64,
    y: f64,
    z: f64,
    vx: f64,
    vy: f64,
    vz: f64,
    mass: f64,
}

fn energy(bodies: &[Body]) -> f64 {
    let mut e = 0.0;
    let n = bodies.len();
    for i in 0..n {
        let bi = &bodies[i];
        e += 0.5 * bi.mass * (bi.vx * bi.vx + bi.vy * bi.vy + bi.vz * bi.vz);
        for j in (i + 1)..n {
            let bj = &bodies[j];
            let dx = bi.x - bj.x;
            let dy = bi.y - bj.y;
            let dz = bi.z - bj.z;
            let dist = (dx * dx + dy * dy + dz * dz + 0.25).sqrt();
            e -= (bi.mass * bj.mass) / dist;
        }
    }
    e
}

fn main() {
    let n = 128usize;
    let steps = 1000;
    let dt = 0.001f64;
    let mut bodies: Vec<Body> = (0..n)
        .map(|i| Body {
            x: ((i * 73 + 19) % 1000) as f64 * 0.01 - 5.0,
            y: ((i * 41 + 53) % 1000) as f64 * 0.01 - 5.0,
            z: ((i * 97 + 11) % 1000) as f64 * 0.01 - 5.0,
            vx: ((i * 13 + 7) % 200) as f64 * 0.001 - 0.1,
            vy: ((i * 29 + 3) % 200) as f64 * 0.001 - 0.1,
            vz: ((i * 61 + 5) % 200) as f64 * 0.001 - 0.1,
            mass: 0.5 + ((i * 37) % 100) as f64 * 0.01,
        })
        .collect();

    for _ in 0..steps {
        for i in 0..n {
            for j in (i + 1)..n {
                let dx = bodies[i].x - bodies[j].x;
                let dy = bodies[i].y - bodies[j].y;
                let dz = bodies[i].z - bodies[j].z;
                let d2 = dx * dx + dy * dy + dz * dz + 0.25;
                let dist = d2.sqrt();
                let mag = dt / (d2 * dist);

                let mi = bodies[i].mass;
                let mj = bodies[j].mass;
                bodies[i].vx -= dx * mj * mag;
                bodies[i].vy -= dy * mj * mag;
                bodies[i].vz -= dz * mj * mag;
                bodies[j].vx += dx * mi * mag;
                bodies[j].vy += dy * mi * mag;
                bodies[j].vz += dz * mi * mag;
            }
        }
        for b in &mut bodies {
            b.x += dt * b.vx;
            b.y += dt * b.vy;
            b.z += dt * b.vz;
        }
    }

    println!("{}", (energy(&bodies) * 1000.0).round() as i64);
}
```

</details>

<details>
<summary>Rust (Super-Optimized)</summary>

```rust
const N: usize = 128;

#[inline(never)]
fn step(
    x: &mut [f64; N],
    y: &mut [f64; N],
    z: &mut [f64; N],
    vx: &mut [f64; N],
    vy: &mut [f64; N],
    vz: &mut [f64; N],
    mass: &[f64; N],
    dt: f64,
) {
    for i in 0..N {
        let xi = x[i];
        let yi = y[i];
        let zi = z[i];
        let mut vxi = vx[i];
        let mut vyi = vy[i];
        let mut vzi = vz[i];
        let mi = mass[i];
        for j in (i + 1)..N {
            let dx = xi - x[j];
            let dy = yi - y[j];
            let dz = zi - z[j];
            let d2 = dx * dx + dy * dy + dz * dz + 0.25;
            let dist = d2.sqrt();
            let mag = dt / (d2 * dist);
            let mj_mag = mass[j] * mag;
            let mi_mag = mi * mag;
            vxi -= dx * mj_mag;
            vyi -= dy * mj_mag;
            vzi -= dz * mj_mag;
            vx[j] += dx * mi_mag;
            vy[j] += dy * mi_mag;
            vz[j] += dz * mi_mag;
        }
        vx[i] = vxi;
        vy[i] = vyi;
        vz[i] = vzi;
    }
    for i in 0..N {
        x[i] += dt * vx[i];
        y[i] += dt * vy[i];
        z[i] += dt * vz[i];
    }
}

fn main() {
    let mut x = [0.0f64; N];
    let mut y = [0.0f64; N];
    let mut z = [0.0f64; N];
    let mut vx = [0.0f64; N];
    let mut vy = [0.0f64; N];
    let mut vz = [0.0f64; N];
    let mut mass = [0.0f64; N];
    let steps = 1000;
    let dt = 0.001f64;

    for i in 0..N {
        x[i] = ((i * 73 + 19) % 1000) as f64 * 0.01 - 5.0;
        y[i] = ((i * 41 + 53) % 1000) as f64 * 0.01 - 5.0;
        z[i] = ((i * 97 + 11) % 1000) as f64 * 0.01 - 5.0;
        vx[i] = ((i * 13 + 7) % 200) as f64 * 0.001 - 0.1;
        vy[i] = ((i * 29 + 3) % 200) as f64 * 0.001 - 0.1;
        vz[i] = ((i * 61 + 5) % 200) as f64 * 0.001 - 0.1;
        mass[i] = 0.5 + ((i * 37) % 100) as f64 * 0.01;
    }

    for _ in 0..steps {
        step(&mut x, &mut y, &mut z, &mut vx, &mut vy, &mut vz, &mass, dt);
    }

    let mut e = 0.0;
    for i in 0..N {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
        for j in (i + 1)..N {
            let dx = x[i] - x[j];
            let dy = y[i] - y[j];
            let dz = z[i] - z[j];
            let dist = (dx * dx + dy * dy + dz * dz + 0.25).sqrt();
            e -= (mass[i] * mass[j]) / dist;
        }
    }

    println!("{}", (e * 1000.0).round() as i64);
}
```

</details>

### `04_mandelbrot`

<details>
<summary>Ocean (Idiomatic)</summary>

```ocean
package main;
import "io";

struct Complex {
    re, im float;
}

func escapeTime(cr, ci float, maxIter int) int {
    z := Complex{re: 0.0, im: 0.0};
    for (iter := 0; iter < maxIter; iter++) {
        zr2 := z.re * z.re;
        zi2 := z.im * z.im;
        if (zr2 + zi2 > 4.0) {
            return iter;
        }
        z = Complex{
            re: zr2 - zi2 + cr,
            im: 2.0 * z.re * z.im + ci,
        };
    }
    return maxIter;
}

func main() {
    w := 1024;
    h := 1024;
    maxIter := 256;
    total := 0;

    for (y := 0; y < h; y++) {
        ci := -1.5 + (y->float / h->float) * 3.0;
        for (x := 0; x < w; x++) {
            cr := -2.0 + (x->float / w->float) * 3.0;
            total += escapeTime(cr, ci, maxIter);
        }
    }
    io.Println(total).unwrap();
}
```

</details>

<details>
<summary>Ocean (Super-Optimized)</summary>

```ocean
package main;
import "io";

func main() {
    w := 1024;
    h := 1024;
    maxIter := 256;
    scale := 3.0 / 1024.0;
    total := 0;

    for (y := 0; y < h; y++) {
        ci := -1.5 + (y->float) * scale;
        ci2 := ci * ci;
        for (x := 0; x < w; x++) {
            cr := -2.0 + (x->float) * scale;
            // Cardioid and period-2 bulb check
            q := (cr - 0.25) * (cr - 0.25) + ci2;
            if (q * (q + (cr - 0.25)) <= 0.25 * ci2) {
                total += maxIter;
                continue;
            }
            if ((cr + 1.0) * (cr + 1.0) + ci2 <= 0.0625) {
                total += maxIter;
                continue;
            }

            zr := 0.0;
            zi := 0.0;
            zr2 := 0.0;
            zi2 := 0.0;
            iter := 0;
            for (; iter + 4 <= maxIter; iter += 4) {
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 1; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 2; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 3; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 4; break; }
            }
            total += iter;
        }
    }
    io.Println(total).unwrap();
}
```

</details>

<details>
<summary>C (Idiomatic)</summary>

```c
#include <stdint.h>
#include <stdio.h>

typedef struct {
    double re;
    double im;
} Complex;

static int escape_time(double cr, double ci, int max_iter) {
    Complex z = {0.0, 0.0};
    for (int iter = 0; iter < max_iter; iter++) {
        double zr2 = z.re * z.re;
        double zi2 = z.im * z.im;
        if (zr2 + zi2 > 4.0) {
            return iter;
        }
        double next_re = zr2 - zi2 + cr;
        double next_im = 2.0 * z.re * z.im + ci;
        z.re = next_re;
        z.im = next_im;
    }
    return max_iter;
}

int main(void) {
    const int w = 1024;
    const int h = 1024;
    const int max_iter = 256;
    int64_t total = 0;

    for (int y = 0; y < h; y++) {
        double ci = -1.5 + ((double)y / (double)h) * 3.0;
        for (int x = 0; x < w; x++) {
            double cr = -2.0 + ((double)x / (double)w) * 3.0;
            total += escape_time(cr, ci, max_iter);
        }
    }
    printf("%lld\n", (long long)total);
    return 0;
}
```

</details>

<details>
<summary>C (Super-Optimized)</summary>

```c
#include <stdint.h>
#include <stdio.h>

int main(void) {
    const int w = 1024;
    const int h = 1024;
    const int max_iter = 256;
    const double scale = 3.0 / 1024.0;
    int64_t total = 0;

    for (int y = 0; y < h; y++) {
        double ci = -1.5 + (double)y * scale;
        double ci2 = ci * ci;
        for (int x = 0; x < w; x++) {
            double cr = -2.0 + (double)x * scale;
            double q = (cr - 0.25) * (cr - 0.25) + ci2;
            if (q * (q + (cr - 0.25)) <= 0.25 * ci2) {
                total += max_iter;
                continue;
            }
            if ((cr + 1.0) * (cr + 1.0) + ci2 <= 0.0625) {
                total += max_iter;
                continue;
            }

            double zr = 0.0, zi = 0.0, zr2 = 0.0, zi2 = 0.0;
            int iter = 0;
            for (; iter + 4 <= max_iter; iter += 4) {
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 1; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 2; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 3; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 4; break; }
            }
            total += iter;
        }
    }
    printf("%lld\n", (long long)total);
    return 0;
}
```

</details>

<details>
<summary>C++ (Idiomatic)</summary>

```cpp
#include <complex>
#include <cstdint>
#include <iostream>

static int escape_time(double cr, double ci, int max_iter) {
    std::complex<double> c(cr, ci);
    std::complex<double> z(0.0, 0.0);
    for (int iter = 0; iter < max_iter; ++iter) {
        if (std::norm(z) > 4.0) {
            return iter;
        }
        z = z * z + c;
    }
    return max_iter;
}

int main() {
    constexpr int w = 1024;
    constexpr int h = 1024;
    constexpr int max_iter = 256;
    int64_t total = 0;

    for (int y = 0; y < h; ++y) {
        double ci = -1.5 + (static_cast<double>(y) / static_cast<double>(h)) * 3.0;
        for (int x = 0; x < w; ++x) {
            double cr = -2.0 + (static_cast<double>(x) / static_cast<double>(w)) * 3.0;
            total += escape_time(cr, ci, max_iter);
        }
    }
    std::cout << total << '\n';
    return 0;
}
```

</details>

<details>
<summary>C++ (Super-Optimized)</summary>

```cpp
#include <cstdint>
#include <cstdio>

int main() {
    constexpr int w = 1024;
    constexpr int h = 1024;
    constexpr int max_iter = 256;
    constexpr double scale = 3.0 / 1024.0;
    int64_t total = 0;

    for (int y = 0; y < h; ++y) {
        const double ci = -1.5 + static_cast<double>(y) * scale;
        const double ci2 = ci * ci;
        for (int x = 0; x < w; ++x) {
            const double cr = -2.0 + static_cast<double>(x) * scale;
            const double q = (cr - 0.25) * (cr - 0.25) + ci2;
            if (q * (q + (cr - 0.25)) <= 0.25 * ci2) {
                total += max_iter;
                continue;
            }
            if ((cr + 1.0) * (cr + 1.0) + ci2 <= 0.0625) {
                total += max_iter;
                continue;
            }

            double zr = 0.0, zi = 0.0, zr2 = 0.0, zi2 = 0.0;
            int iter = 0;
            for (; iter + 4 <= max_iter; iter += 4) {
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 1; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 2; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 3; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if (zr2 + zi2 > 4.0) { iter += 4; break; }
            }
            total += iter;
        }
    }
    std::printf("%lld\n", static_cast<long long>(total));
    return 0;
}
```

</details>

<details>
<summary>Rust (Idiomatic)</summary>

```rust
struct Complex {
    re: f64,
    im: f64,
}

fn escape_time(cr: f64, ci: f64, max_iter: i64) -> i64 {
    let mut z = Complex { re: 0.0, im: 0.0 };
    for iter in 0..max_iter {
        let zr2 = z.re * z.re;
        let zi2 = z.im * z.im;
        if zr2 + zi2 > 4.0 {
            return iter;
        }
        z = Complex {
            re: zr2 - zi2 + cr,
            im: 2.0 * z.re * z.im + ci,
        };
    }
    max_iter
}

fn main() {
    let w = 1024;
    let h = 1024;
    let max_iter = 256;
    let mut total: i64 = 0;

    for y in 0..h {
        let ci = -1.5 + (y as f64 / h as f64) * 3.0;
        for x in 0..w {
            let cr = -2.0 + (x as f64 / w as f64) * 3.0;
            total += escape_time(cr, ci, max_iter);
        }
    }
    println!("{}", total);
}
```

</details>

<details>
<summary>Rust (Super-Optimized)</summary>

```rust
fn main() {
    let w = 1024;
    let h = 1024;
    let max_iter: i64 = 256;
    let scale = 3.0 / 1024.0;
    let mut total: i64 = 0;

    for y in 0..h {
        let ci = -1.5 + y as f64 * scale;
        let ci2 = ci * ci;
        for x in 0..w {
            let cr = -2.0 + x as f64 * scale;
            let q = (cr - 0.25) * (cr - 0.25) + ci2;
            if q * (q + (cr - 0.25)) <= 0.25 * ci2 {
                total += max_iter;
                continue;
            }
            if (cr + 1.0) * (cr + 1.0) + ci2 <= 0.0625 {
                total += max_iter;
                continue;
            }

            let mut zr = 0.0f64;
            let mut zi = 0.0f64;
            let mut zr2 = 0.0f64;
            let mut zi2 = 0.0f64;
            let mut iter: i64 = 0;
            while iter + 4 <= max_iter {
                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if zr2 + zi2 > 4.0 { iter += 1; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if zr2 + zi2 > 4.0 { iter += 2; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if zr2 + zi2 > 4.0 { iter += 3; break; }

                zi = 2.0 * zr * zi + ci;
                zr = zr2 - zi2 + cr;
                zr2 = zr * zr;
                zi2 = zi * zi;
                if zr2 + zi2 > 4.0 { iter += 4; break; }

                iter += 4;
            }
            total += iter;
        }
    }
    println!("{}", total);
}
```

</details>

### `05_sort`

<details>
<summary>Ocean (Idiomatic)</summary>

```ocean
package main;
import "io";
import "sort";

func main() {
    n := 1000000;
    arr := [n]int;
    state: uint = 1311768467463790320; // 0x123456789ABCDEF0

    for (i := 0; i < n; i++) {
        state = state ^ (state >> 12);
        state = state ^ (state << 25);
        state = state ^ (state >> 27);
        val := (state * 2685821657736338717) & 9223372036854775807;
        arr[i] = val->int;
    }

    sort.Ints(&arr);

    for (i := 1; i < n; i++) {
        if (arr[i] < arr[i - 1]) {
            panic "not sorted";
        }
    }

    checksum := arr[0] ^ arr[n / 4] ^ arr[n / 2] ^ arr[(3 * n) / 4] ^ arr[n - 1];
    io.Println(checksum).unwrap();
}
```

</details>

<details>
<summary>Ocean (Super-Optimized)</summary>

```ocean
package main;
import "io";

extern *void malloc(uint size);
extern *void memset(*void ptr, i32 val, uint size);
extern void free(*void ptr);

func main() {
    n := 1000000;
    aMem := extern.malloc((n * 8)->uint);
    bMem := extern.malloc((n * 8)->uint);
    cMem := extern.malloc(2048);
    src := aMem->(buffer<uint>);
    dst := bMem->(buffer<uint>);
    counts := cMem->(buffer<int>);

    state: uint = 1311768467463790320;
    for (i := 0; i < n; i++) {
        state = state ^ (state >> 12);
        state = state ^ (state << 25);
        state = state ^ (state >> 27);
        src[i] = (state * 2685821657736338717) & 9223372036854775807;
    }

    // 8-pass LSD radix sort (8 bits per pass)
    for (pass := 0; pass < 8; pass++) {
        shift := (pass * 8)->uint;
        extern.memset(cMem, 0, 2048);
        for (i := 0; i < n; i++) {
            b := ((src[i] >> shift) & 255)->int;
            counts[b]++;
        }
        sum := 0;
        for (b := 0; b < 256; b++) {
            c := counts[b];
            counts[b] = sum;
            sum += c;
        }
        for (i := 0; i < n; i++) {
            v := src[i];
            b := ((v >> shift) & 255)->int;
            pos := counts[b];
            dst[pos] = v;
            counts[b] = pos + 1;
        }
        tmp := src;
        src = dst;
        dst = tmp;
    }

    for (i := 1; i < n; i++) {
        if (src[i] < src[i - 1]) {
            panic "not sorted";
        }
    }

    checksum := (src[0] ^ src[n / 4] ^ src[n / 2] ^ src[(3 * n) / 4] ^ src[n - 1])->int;
    extern.free(aMem);
    extern.free(bMem);
    extern.free(cMem);
    io.Println(checksum).unwrap();
}
```

</details>

<details>
<summary>C (Idiomatic)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static int cmp_i64(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a;
    int64_t y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

int main(void) {
    const int n = 1000000;
    int64_t *arr = malloc((size_t)n * sizeof(int64_t));
    if (!arr) return 1;

    uint64_t state = 0x123456789ABCDEF0ULL;
    for (int i = 0; i < n; i++) {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        arr[i] = (int64_t)((state * 2685821657736338717ULL) & 0x7FFFFFFFFFFFFFFFULL);
    }

    qsort(arr, (size_t)n, sizeof(int64_t), cmp_i64);

    for (int i = 1; i < n; i++) {
        if (arr[i] < arr[i - 1]) return 2;
    }

    int64_t checksum = arr[0] ^ arr[n / 4] ^ arr[n / 2] ^ arr[(3 * n) / 4] ^ arr[n - 1];
    free(arr);
    printf("%lld\n", (long long)checksum);
    return 0;
}
```

</details>

<details>
<summary>C (Super-Optimized)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    const int n = 1000000;
    uint64_t *a = malloc((size_t)n * sizeof(uint64_t));
    uint64_t *b = malloc((size_t)n * sizeof(uint64_t));
    if (!a || !b) return 1;

    uint64_t state = 0x123456789ABCDEF0ULL;
    for (int i = 0; i < n; i++) {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        a[i] = (state * 2685821657736338717ULL) & 0x7FFFFFFFFFFFFFFFULL;
    }

    uint64_t *src = a;
    uint64_t *dst = b;
    int counts[256];

    for (int pass = 0; pass < 8; pass++) {
        int shift = pass * 8;
        memset(counts, 0, sizeof(counts));
        for (int i = 0; i < n; i++) {
            counts[(src[i] >> shift) & 255]++;
        }
        int sum = 0;
        for (int k = 0; k < 256; k++) {
            int c = counts[k];
            counts[k] = sum;
            sum += c;
        }
        for (int i = 0; i < n; i++) {
            uint64_t v = src[i];
            dst[counts[(v >> shift) & 255]++] = v;
        }
        uint64_t *tmp = src;
        src = dst;
        dst = tmp;
    }

    for (int i = 1; i < n; i++) {
        if (src[i] < src[i - 1]) return 2;
    }

    int64_t checksum = (int64_t)(src[0] ^ src[n / 4] ^ src[n / 2] ^ src[(3 * n) / 4] ^ src[n - 1]);
    free(a);
    free(b);
    printf("%lld\n", (long long)checksum);
    return 0;
}
```

</details>

<details>
<summary>C++ (Idiomatic)</summary>

```cpp
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    constexpr int n = 1000000;
    std::vector<int64_t> arr(n);

    uint64_t state = 0x123456789ABCDEF0ULL;
    for (int i = 0; i < n; ++i) {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        arr[i] = static_cast<int64_t>((state * 2685821657736338717ULL) & 0x7FFFFFFFFFFFFFFFULL);
    }

    std::sort(arr.begin(), arr.end());

    for (int i = 1; i < n; ++i) {
        if (arr[i] < arr[i - 1]) return 2;
    }

    int64_t checksum = arr[0] ^ arr[n / 4] ^ arr[n / 2] ^ arr[(3 * n) / 4] ^ arr[n - 1];
    std::cout << checksum << '\n';
    return 0;
}
```

</details>

<details>
<summary>C++ (Super-Optimized)</summary>

```cpp
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

int main() {
    constexpr int n = 1000000;
    std::vector<uint64_t> a(n);
    std::vector<uint64_t> b(n);

    uint64_t state = 0x123456789ABCDEF0ULL;
    for (int i = 0; i < n; ++i) {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        a[i] = (state * 2685821657736338717ULL) & 0x7FFFFFFFFFFFFFFFULL;
    }

    uint64_t *src = a.data();
    uint64_t *dst = b.data();
    int counts[256];

    for (int pass = 0; pass < 8; ++pass) {
        int shift = pass * 8;
        std::memset(counts, 0, sizeof(counts));
        for (int i = 0; i < n; ++i) {
            counts[(src[i] >> shift) & 255]++;
        }
        int sum = 0;
        for (int k = 0; k < 256; ++k) {
            int c = counts[k];
            counts[k] = sum;
            sum += c;
        }
        for (int i = 0; i < n; ++i) {
            uint64_t v = src[i];
            dst[counts[(v >> shift) & 255]++] = v;
        }
        std::swap(src, dst);
    }

    for (int i = 1; i < n; ++i) {
        if (src[i] < src[i - 1]) return 2;
    }

    int64_t checksum = static_cast<int64_t>(src[0] ^ src[n / 4] ^ src[n / 2] ^ src[(3 * n) / 4] ^ src[n - 1]);
    std::printf("%lld\n", static_cast<long long>(checksum));
    return 0;
}
```

</details>

<details>
<summary>Rust (Idiomatic)</summary>

```rust
fn main() {
    let n: usize = 1_000_000;
    let mut arr = Vec::with_capacity(n);
    let mut state: u64 = 0x1234_5678_9ABC_DEF0;

    for _ in 0..n {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        arr.push(((state.wrapping_mul(2685821657736338717)) & 0x7FFF_FFFF_FFFF_FFFF) as i64);
    }

    arr.sort();

    for i in 1..n {
        assert!(arr[i] >= arr[i - 1]);
    }

    let checksum = arr[0] ^ arr[n / 4] ^ arr[n / 2] ^ arr[(3 * n) / 4] ^ arr[n - 1];
    println!("{}", checksum);
}
```

</details>

<details>
<summary>Rust (Super-Optimized)</summary>

```rust
fn main() {
    let n: usize = 1_000_000;
    let mut a = vec![0u64; n];
    let mut b = vec![0u64; n];

    let mut state: u64 = 0x1234_5678_9ABC_DEF0;
    for v in &mut a {
        state ^= state >> 12;
        state ^= state << 25;
        state ^= state >> 27;
        *v = state.wrapping_mul(2685821657736338717) & 0x7FFF_FFFF_FFFF_FFFF;
    }

    let mut src = &mut a;
    let mut dst = &mut b;
    let mut counts = [0usize; 256];

    for pass in 0..8 {
        let shift = pass * 8;
        counts.fill(0);
        for &v in src.iter() {
            unsafe {
                *counts.get_unchecked_mut(((v >> shift) & 255) as usize) += 1;
            }
        }
        let mut sum = 0usize;
        for c in &mut counts {
            let cur = *c;
            *c = sum;
            sum += cur;
        }
        for &v in src.iter() {
            unsafe {
                let slot = counts.get_unchecked_mut(((v >> shift) & 255) as usize);
                *dst.get_unchecked_mut(*slot) = v;
                *slot += 1;
            }
        }
        std::mem::swap(&mut src, &mut dst);
    }

    for i in 1..n {
        assert!(src[i] >= src[i - 1]);
    }

    let checksum = (src[0] ^ src[n / 4] ^ src[n / 2] ^ src[(3 * n) / 4] ^ src[n - 1]) as i64;
    println!("{}", checksum);
}
```

</details>

### `06_wordfreq`

<details>
<summary>Ocean (Idiomatic)</summary>

```ocean
package main;
import "io";

func makeWord(id int) string {
    buf: [8]i8;
    for (k := 0; k < 8; k++) {
        buf[k] = (97 + ((id >> (k * 2)) & 15))->i8;
    }
    return buf[:]->string;
}

func main() {
    n := 500000;
    counts := make(map[string]int);

    for (t := 0; t < n; t++) {
        id := (((t->uint * 2654435761) >> 16) & 32767)->int;
        w := makeWord(id);
        c, ok := counts[w];
        if (ok) {
            counts[w] = c + 1;
        } else {
            counts[w] = 1;
        }
    }

    sumSq := 0;
    for (_, c := range counts) {
        sumSq += c * c;
    }
    io.Printfln("{} {}", len(counts), sumSq).unwrap();
}
```

</details>

<details>
<summary>Ocean (Super-Optimized)</summary>

```ocean
package main;
import "io";

extern *void calloc(uint count, uint size);
extern void free(*void ptr);

func main() {
    n := 500000;
    cap := 65536;
    mask := cap - 1;

    keysMem := extern.calloc(cap->uint, 8);
    valsMem := extern.calloc(cap->uint, 8);
    keys := keysMem->(buffer<uint>);
    vals := valsMem->(buffer<int>);

    for (t := 0; t < n; t++) {
        id := (((t->uint * 2654435761) >> 16) & 32767);
        // Pack the 8-byte ASCII word losslessly into a u64
        key: uint = 0;
        for (k := 0; k < 8; k++) {
            ch := 97 + ((id >> (k * 2)->uint) & 15);
            key = key | (ch << (k * 8)->uint);
        }

        slot := (((key * 11400714819323198485) >> 48)->int) & mask;
        for (;;) {
            kcur := keys[slot];
            if (kcur == key) {
                vals[slot]++;
                break;
            }
            if (kcur == 0) {
                keys[slot] = key;
                vals[slot] = 1;
                break;
            }
            slot = (slot + 1) & mask;
        }
    }

    unique := 0;
    sumSq := 0;
    for (i := 0; i < cap; i++) {
        c := vals[i];
        if (c > 0) {
            unique++;
            sumSq += c * c;
        }
    }

    extern.free(keysMem);
    extern.free(valsMem);
    io.Printfln("{} {}", unique, sumSq).unwrap();
}
```

</details>

<details>
<summary>C (Idiomatic)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct Entry {
    char key[9];
    int64_t val;
    struct Entry *next;
} Entry;

static uint64_t fnv1a(const char *s) {
    uint64_t h = 14695981039346656037ULL;
    for (int i = 0; i < 8; i++) {
        h ^= (uint8_t)s[i];
        h *= 1099511628211ULL;
    }
    return h;
}

int main(void) {
    const int n = 500000;
    const size_t buckets = 65536;
    Entry **table = calloc(buckets, sizeof(Entry *));
    if (!table) return 1;

    char buf[9];
    buf[8] = '\0';
    int64_t unique = 0;

    for (int t = 0; t < n; t++) {
        uint64_t id = (((uint64_t)t * 2654435761ULL) >> 16) & 32767ULL;
        for (int k = 0; k < 8; k++) {
            buf[k] = (char)('a' + ((id >> (k * 2)) & 15));
        }
        size_t idx = fnv1a(buf) & (buckets - 1);
        Entry *e = table[idx];
        while (e) {
            if (memcmp(e->key, buf, 8) == 0) {
                e->val++;
                break;
            }
            e = e->next;
        }
        if (!e) {
            e = malloc(sizeof(Entry));
            memcpy(e->key, buf, 9);
            e->val = 1;
            e->next = table[idx];
            table[idx] = e;
            unique++;
        }
    }

    int64_t sum_sq = 0;
    for (size_t i = 0; i < buckets; i++) {
        Entry *e = table[i];
        while (e) {
            sum_sq += e->val * e->val;
            Entry *next = e->next;
            free(e);
            e = next;
        }
    }
    free(table);
    printf("%lld %lld\n", (long long)unique, (long long)sum_sq);
    return 0;
}
```

</details>

<details>
<summary>C (Super-Optimized)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    const int n = 500000;
    const uint32_t cap = 65536;
    const uint32_t mask = cap - 1;

    uint64_t *keys = calloc(cap, sizeof(uint64_t));
    int64_t *vals = calloc(cap, sizeof(int64_t));
    if (!keys || !vals) return 1;

    for (int t = 0; t < n; t++) {
        uint64_t id = (((uint64_t)t * 2654435761ULL) >> 16) & 32767ULL;
        uint64_t key = 0;
        for (int k = 0; k < 8; k++) {
            uint64_t ch = 97ULL + ((id >> (k * 2)) & 15ULL);
            key |= ch << (k * 8);
        }

        uint32_t slot = (uint32_t)((key * 11400714819323198485ULL) >> 48) & mask;
        for (;;) {
            uint64_t kcur = keys[slot];
            if (kcur == key) {
                vals[slot]++;
                break;
            }
            if (kcur == 0) {
                keys[slot] = key;
                vals[slot] = 1;
                break;
            }
            slot = (slot + 1) & mask;
        }
    }

    int64_t unique = 0;
    int64_t sum_sq = 0;
    for (uint32_t i = 0; i < cap; i++) {
        int64_t c = vals[i];
        if (c > 0) {
            unique++;
            sum_sq += c * c;
        }
    }

    free(keys);
    free(vals);
    printf("%lld %lld\n", (long long)unique, (long long)sum_sq);
    return 0;
}
```

</details>

<details>
<summary>C++ (Idiomatic)</summary>

```cpp
#include <cstdint>
#include <iostream>
#include <string>
#include <unordered_map>

int main() {
    constexpr int n = 500000;
    std::unordered_map<std::string, int64_t> counts;

    for (int t = 0; t < n; ++t) {
        uint64_t id = ((static_cast<uint64_t>(t) * 2654435761ULL) >> 16) & 32767ULL;
        std::string w(8, 'a');
        for (int k = 0; k < 8; ++k) {
            w[k] = static_cast<char>('a' + ((id >> (k * 2)) & 15));
        }
        counts[w]++;
    }

    int64_t sum_sq = 0;
    for (const auto &[k, c] : counts) {
        sum_sq += c * c;
    }
    std::cout << counts.size() << ' ' << sum_sq << '\n';
    return 0;
}
```

</details>

<details>
<summary>C++ (Super-Optimized)</summary>

```cpp
#include <cstdint>
#include <cstdio>
#include <vector>

int main() {
    constexpr int n = 500000;
    constexpr uint32_t cap = 65536;
    constexpr uint32_t mask = cap - 1;

    std::vector<uint64_t> keys(cap, 0);
    std::vector<int64_t> vals(cap, 0);
    uint64_t *kptr = keys.data();
    int64_t *vptr = vals.data();

    for (int t = 0; t < n; ++t) {
        uint64_t id = ((static_cast<uint64_t>(t) * 2654435761ULL) >> 16) & 32767ULL;
        uint64_t key = 0;
        for (int k = 0; k < 8; ++k) {
            uint64_t ch = 97ULL + ((id >> (k * 2)) & 15ULL);
            key |= ch << (k * 8);
        }

        uint32_t slot = static_cast<uint32_t>((key * 11400714819323198485ULL) >> 48) & mask;
        for (;;) {
            uint64_t kcur = kptr[slot];
            if (kcur == key) {
                vptr[slot]++;
                break;
            }
            if (kcur == 0) {
                kptr[slot] = key;
                vptr[slot] = 1;
                break;
            }
            slot = (slot + 1) & mask;
        }
    }

    int64_t unique = 0;
    int64_t sum_sq = 0;
    for (uint32_t i = 0; i < cap; ++i) {
        int64_t c = vptr[i];
        if (c > 0) {
            unique++;
            sum_sq += c * c;
        }
    }

    std::printf("%lld %lld\n", static_cast<long long>(unique), static_cast<long long>(sum_sq));
    return 0;
}
```

</details>

<details>
<summary>Rust (Idiomatic)</summary>

```rust
use std::collections::HashMap;

fn main() {
    let n: usize = 500_000;
    let mut counts: HashMap<String, i64> = HashMap::new();

    for t in 0..n {
        let id = ((t as u64).wrapping_mul(2654435761) >> 16) & 32767;
        let mut bytes = [0u8; 8];
        for k in 0..8 {
            bytes[k] = b'a' + ((id >> (k * 2)) & 15) as u8;
        }
        let w = String::from_utf8(bytes.to_vec()).unwrap();
        *counts.entry(w).or_insert(0) += 1;
    }

    let sum_sq: i64 = counts.values().map(|&c| c * c).sum();
    println!("{} {}", counts.len(), sum_sq);
}
```

</details>

<details>
<summary>Rust (Super-Optimized)</summary>

```rust
fn main() {
    let n: usize = 500_000;
    const CAP: usize = 65536;
    const MASK: usize = CAP - 1;

    let mut keys = vec![0u64; CAP];
    let mut vals = vec![0i64; CAP];

    for t in 0..n {
        let id = ((t as u64).wrapping_mul(2654435761) >> 16) & 32767;
        let mut key: u64 = 0;
        for k in 0..8 {
            let ch = 97u64 + ((id >> (k * 2)) & 15);
            key |= ch << (k * 8);
        }

        let mut slot = ((key.wrapping_mul(11400714819323198485)) >> 48) as usize & MASK;
        unsafe {
            loop {
                let kcur = *keys.get_unchecked(slot);
                if kcur == key {
                    *vals.get_unchecked_mut(slot) += 1;
                    break;
                }
                if kcur == 0 {
                    *keys.get_unchecked_mut(slot) = key;
                    *vals.get_unchecked_mut(slot) = 1;
                    break;
                }
                slot = (slot + 1) & MASK;
            }
        }
    }

    let mut unique: i64 = 0;
    let mut sum_sq: i64 = 0;
    for &c in &vals {
        if c > 0 {
            unique += 1;
            sum_sq += c * c;
        }
    }
    println!("{} {}", unique, sum_sq);
}
```

</details>

### `07_dijkstra`

<details>
<summary>Ocean (Idiomatic)</summary>

```ocean
package main;
import "io";

struct Edge {
    to int;
    weight int;
}

struct HeapItem {
    dist int;
    node int;
}

func heapPush(h *[]HeapItem, item HeapItem) {
    h.append(item);
    idx := len(*h) - 1;
    for (idx > 0) {
        parent := (idx - 1) / 2;
        if ((*h)[parent].dist <= (*h)[idx].dist) {
            break;
        }
        tmp := (*h)[parent];
        (*h)[parent] = (*h)[idx];
        (*h)[idx] = tmp;
        idx = parent;
    }
}

func heapPop(h *[]HeapItem) HeapItem {
    top := (*h)[0];
    last := h.pop();
    n := len(*h);
    if (n > 0) {
        (*h)[0] = last;
        idx := 0;
        for (;;) {
            left := idx * 2 + 1;
            right := left + 1;
            smallest := idx;
            if (left < n && (*h)[left].dist < (*h)[smallest].dist) {
                smallest = left;
            }
            if (right < n && (*h)[right].dist < (*h)[smallest].dist) {
                smallest = right;
            }
            if (smallest == idx) {
                break;
            }
            tmp := (*h)[idx];
            (*h)[idx] = (*h)[smallest];
            (*h)[smallest] = tmp;
            idx = smallest;
        }
    }
    return top;
}

func main() {
    vCount := 100000;
    deg := 6;
    inf := 1000000000000000;

    adj := [vCount][]Edge;
    for (u := 0; u < vCount; u++) {
        edges := make([]Edge);
        for (k := 0; k < deg; k++) {
            h := (u * deg + k + 1)->uint;
            s := h * 6364136223846793005 + 1442695040888963407;
            to := ((s >> 16) % vCount->uint)->int;
            w := (1 + ((s >> 33) % 1000))->int;
            edges.append(Edge{to: to, weight: w});
        }
        adj[u] = edges;
    }

    dist := [vCount]int;
    for (i := 0; i < vCount; i++) {
        dist[i] = inf;
    }
    dist[0] = 0;

    heap := make([]HeapItem);
    heapPush(&heap, HeapItem{dist: 0, node: 0});

    for (len(heap) > 0) {
        cur := heapPop(&heap);
        if (cur.dist > dist[cur.node]) {
            continue;
        }
        edges := adj[cur.node];
        for (i := 0; i < len(edges); i++) {
            e := edges[i];
            nd := cur.dist + e.weight;
            if (nd < dist[e.to]) {
                dist[e.to] = nd;
                heapPush(&heap, HeapItem{dist: nd, node: e.to});
            }
        }
    }

    reachable := 0;
    totalDist := 0;
    for (i := 0; i < vCount; i++) {
        if (dist[i] < inf) {
            reachable++;
            totalDist += dist[i];
        }
    }
    io.Printfln("{} {}", reachable, totalDist).unwrap();
}
```

</details>

<details>
<summary>Ocean (Super-Optimized)</summary>

```ocean
package main;
import "io";

extern *void malloc(uint size);
extern void free(*void ptr);

func main() {
    vCount := 100000;
    deg := 6;
    eCount := vCount * deg;
    inf := 1000000000000000;

    toMem := extern.malloc((eCount * 4)->uint);
    wMem := extern.malloc((eCount * 4)->uint);
    distMem := extern.malloc((vCount * 8)->uint);
    hDistMem := extern.malloc((eCount * 8)->uint);
    hNodeMem := extern.malloc((eCount * 4)->uint);

    edgeTo := toMem->(buffer<i32>);
    edgeW := wMem->(buffer<i32>);
    dist := distMem->(buffer<int>);
    hDist := hDistMem->(buffer<int>);
    hNode := hNodeMem->(buffer<i32>);

    for (u := 0; u < vCount; u++) {
        base := u * deg;
        for (k := 0; k < deg; k++) {
            h := (base + k + 1)->uint;
            s := h * 6364136223846793005 + 1442695040888963407;
            edgeTo[base + k] = ((s >> 16) % vCount->uint)->i32;
            edgeW[base + k] = (1 + ((s >> 33) % 1000))->i32;
        }
        dist[u] = inf;
    }
    dist[0] = 0;

    // 4-ary min-heap
    hLen := 1;
    hDist[0] = 0;
    hNode[0] = 0;

    for (hLen > 0) {
        d := hDist[0];
        u := hNode[0]->int;
        hLen--;
        if (hLen > 0) {
            ld := hDist[hLen];
            ln := hNode[hLen];
            idx := 0;
            for (;;) {
                c := (idx << 2) + 1;
                if (c >= hLen) break;
                best := c;
                bestD := hDist[c];
                cEnd := c + 4;
                if (cEnd > hLen) cEnd = hLen;
                for (k := c + 1; k < cEnd; k++) {
                    kd := hDist[k];
                    if (kd < bestD) {
                        bestD = kd;
                        best = k;
                    }
                }
                if (ld <= bestD) break;
                hDist[idx] = bestD;
                hNode[idx] = hNode[best];
                idx = best;
            }
            hDist[idx] = ld;
            hNode[idx] = ln;
        }

        if (d > dist[u]) continue;

        base := u * deg;
        for (k := 0; k < deg; k++) {
            v := edgeTo[base + k]->int;
            nd := d + edgeW[base + k]->int;
            if (nd < dist[v]) {
                dist[v] = nd;
                pos := hLen;
                hLen++;
                for (pos > 0) {
                    p := (pos - 1) >> 2;
                    if (hDist[p] <= nd) break;
                    hDist[pos] = hDist[p];
                    hNode[pos] = hNode[p];
                    pos = p;
                }
                hDist[pos] = nd;
                hNode[pos] = v->i32;
            }
        }
    }

    reachable := 0;
    totalDist := 0;
    for (i := 0; i < vCount; i++) {
        if (dist[i] < inf) {
            reachable++;
            totalDist += dist[i];
        }
    }

    extern.free(toMem);
    extern.free(wMem);
    extern.free(distMem);
    extern.free(hDistMem);
    extern.free(hNodeMem);
    io.Printfln("{} {}", reachable, totalDist).unwrap();
}
```

</details>

<details>
<summary>C (Idiomatic)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int to;
    int weight;
} Edge;

typedef struct {
    Edge *data;
    int len;
    int cap;
} EdgeList;

typedef struct {
    int64_t dist;
    int node;
} HeapItem;

typedef struct {
    HeapItem *data;
    int len;
    int cap;
} MinHeap;

static void heap_push(MinHeap *h, HeapItem item) {
    if (h->len == h->cap) {
        h->cap = h->cap ? h->cap * 2 : 64;
        h->data = realloc(h->data, (size_t)h->cap * sizeof(HeapItem));
    }
    int idx = h->len++;
    h->data[idx] = item;
    while (idx > 0) {
        int parent = (idx - 1) / 2;
        if (h->data[parent].dist <= h->data[idx].dist) break;
        HeapItem tmp = h->data[parent];
        h->data[parent] = h->data[idx];
        h->data[idx] = tmp;
        idx = parent;
    }
}

static HeapItem heap_pop(MinHeap *h) {
    HeapItem top = h->data[0];
    HeapItem last = h->data[--h->len];
    if (h->len > 0) {
        h->data[0] = last;
        int idx = 0;
        for (;;) {
            int left = idx * 2 + 1;
            int right = left + 1;
            int smallest = idx;
            if (left < h->len && h->data[left].dist < h->data[smallest].dist) smallest = left;
            if (right < h->len && h->data[right].dist < h->data[smallest].dist) smallest = right;
            if (smallest == idx) break;
            HeapItem tmp = h->data[idx];
            h->data[idx] = h->data[smallest];
            h->data[smallest] = tmp;
            idx = smallest;
        }
    }
    return top;
}

int main(void) {
    const int v_count = 100000;
    const int deg = 6;
    const int64_t inf = 1000000000000000LL;

    EdgeList *adj = calloc((size_t)v_count, sizeof(EdgeList));
    for (int u = 0; u < v_count; u++) {
        adj[u].data = malloc((size_t)deg * sizeof(Edge));
        adj[u].len = deg;
        adj[u].cap = deg;
        for (int k = 0; k < deg; k++) {
            uint64_t h = (uint64_t)(u * deg + k + 1);
            uint64_t s = h * 6364136223846793005ULL + 1442695040888963407ULL;
            adj[u].data[k].to = (int)((s >> 16) % (uint64_t)v_count);
            adj[u].data[k].weight = (int)(1 + ((s >> 33) % 1000ULL));
        }
    }

    int64_t *dist = malloc((size_t)v_count * sizeof(int64_t));
    for (int i = 0; i < v_count; i++) dist[i] = inf;
    dist[0] = 0;

    MinHeap heap = {NULL, 0, 0};
    heap_push(&heap, (HeapItem){0, 0});

    while (heap.len > 0) {
        HeapItem cur = heap_pop(&heap);
        if (cur.dist > dist[cur.node]) continue;
        EdgeList *el = &adj[cur.node];
        for (int i = 0; i < el->len; i++) {
            Edge e = el->data[i];
            int64_t nd = cur.dist + e.weight;
            if (nd < dist[e.to]) {
                dist[e.to] = nd;
                heap_push(&heap, (HeapItem){nd, e.to});
            }
        }
    }

    int64_t reachable = 0, total_dist = 0;
    for (int i = 0; i < v_count; i++) {
        if (dist[i] < inf) {
            reachable++;
            total_dist += dist[i];
        }
    }

    for (int u = 0; u < v_count; u++) free(adj[u].data);
    free(adj);
    free(dist);
    free(heap.data);
    printf("%lld %lld\n", (long long)reachable, (long long)total_dist);
    return 0;
}
```

</details>

<details>
<summary>C (Super-Optimized)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
    const int v_count = 100000;
    const int deg = 6;
    const int e_count = v_count * deg;
    const int64_t inf = 1000000000000000LL;

    int32_t *edge_to = malloc((size_t)e_count * sizeof(int32_t));
    int32_t *edge_w = malloc((size_t)e_count * sizeof(int32_t));
    int64_t *dist = malloc((size_t)v_count * sizeof(int64_t));
    int64_t *h_dist = malloc((size_t)e_count * sizeof(int64_t));
    int32_t *h_node = malloc((size_t)e_count * sizeof(int32_t));

    for (int u = 0; u < v_count; u++) {
        int base = u * deg;
        for (int k = 0; k < deg; k++) {
            uint64_t h = (uint64_t)(base + k + 1);
            uint64_t s = h * 6364136223846793005ULL + 1442695040888963407ULL;
            edge_to[base + k] = (int32_t)((s >> 16) % (uint64_t)v_count);
            edge_w[base + k] = (int32_t)(1 + ((s >> 33) % 1000ULL));
        }
        dist[u] = inf;
    }
    dist[0] = 0;

    int h_len = 1;
    h_dist[0] = 0;
    h_node[0] = 0;

    while (h_len > 0) {
        int64_t d = h_dist[0];
        int u = h_node[0];
        h_len--;
        if (h_len > 0) {
            int64_t ld = h_dist[h_len];
            int32_t ln = h_node[h_len];
            int idx = 0;
            for (;;) {
                int c = (idx << 2) + 1;
                if (c >= h_len) break;
                int best = c;
                int64_t best_d = h_dist[c];
                int c_end = c + 4;
                if (c_end > h_len) c_end = h_len;
                for (int k = c + 1; k < c_end; k++) {
                    int64_t kd = h_dist[k];
                    if (kd < best_d) {
                        best_d = kd;
                        best = k;
                    }
                }
                if (ld <= best_d) break;
                h_dist[idx] = best_d;
                h_node[idx] = h_node[best];
                idx = best;
            }
            h_dist[idx] = ld;
            h_node[idx] = ln;
        }

        if (d > dist[u]) continue;

        int base = u * deg;
        for (int k = 0; k < deg; k++) {
            int v = edge_to[base + k];
            int64_t nd = d + edge_w[base + k];
            if (nd < dist[v]) {
                dist[v] = nd;
                int pos = h_len++;
                while (pos > 0) {
                    int p = (pos - 1) >> 2;
                    if (h_dist[p] <= nd) break;
                    h_dist[pos] = h_dist[p];
                    h_node[pos] = h_node[p];
                    pos = p;
                }
                h_dist[pos] = nd;
                h_node[pos] = (int32_t)v;
            }
        }
    }

    int64_t reachable = 0, total_dist = 0;
    for (int i = 0; i < v_count; i++) {
        if (dist[i] < inf) {
            reachable++;
            total_dist += dist[i];
        }
    }

    free(edge_to);
    free(edge_w);
    free(dist);
    free(h_dist);
    free(h_node);
    printf("%lld %lld\n", (long long)reachable, (long long)total_dist);
    return 0;
}
```

</details>

<details>
<summary>C++ (Idiomatic)</summary>

```cpp
#include <cstdint>
#include <functional>
#include <iostream>
#include <queue>
#include <utility>
#include <vector>

struct Edge {
    int to;
    int weight;
};

int main() {
    constexpr int v_count = 100000;
    constexpr int deg = 6;
    constexpr int64_t inf = 1000000000000000LL;

    std::vector<std::vector<Edge>> adj(v_count);
    for (int u = 0; u < v_count; ++u) {
        adj[u].reserve(deg);
        for (int k = 0; k < deg; ++k) {
            uint64_t h = static_cast<uint64_t>(u * deg + k + 1);
            uint64_t s = h * 6364136223846793005ULL + 1442695040888963407ULL;
            int to = static_cast<int>((s >> 16) % static_cast<uint64_t>(v_count));
            int w = static_cast<int>(1 + ((s >> 33) % 1000ULL));
            adj[u].push_back(Edge{to, w});
        }
    }

    std::vector<int64_t> dist(v_count, inf);
    dist[0] = 0;

    using P = std::pair<int64_t, int>;
    std::priority_queue<P, std::vector<P>, std::greater<P>> pq;
    pq.push({0, 0});

    while (!pq.empty()) {
        auto [d, u] = pq.top();
        pq.pop();
        if (d > dist[u]) continue;
        for (const auto &e : adj[u]) {
            int64_t nd = d + e.weight;
            if (nd < dist[e.to]) {
                dist[e.to] = nd;
                pq.push({nd, e.to});
            }
        }
    }

    int64_t reachable = 0, total_dist = 0;
    for (int64_t d : dist) {
        if (d < inf) {
            ++reachable;
            total_dist += d;
        }
    }
    std::cout << reachable << ' ' << total_dist << '\n';
    return 0;
}
```

</details>

<details>
<summary>C++ (Super-Optimized)</summary>

```cpp
#include <cstdint>
#include <cstdio>
#include <vector>

int main() {
    constexpr int v_count = 100000;
    constexpr int deg = 6;
    constexpr int e_count = v_count * deg;
    constexpr int64_t inf = 1000000000000000LL;

    std::vector<int32_t> edge_to(e_count);
    std::vector<int32_t> edge_w(e_count);
    std::vector<int64_t> dist(v_count, inf);
    std::vector<int64_t> h_dist(e_count);
    std::vector<int32_t> h_node(e_count);

    int32_t *to_ptr = edge_to.data();
    int32_t *w_ptr = edge_w.data();
    int64_t *d_ptr = dist.data();
    int64_t *hd = h_dist.data();
    int32_t *hn = h_node.data();

    for (int u = 0; u < v_count; ++u) {
        int base = u * deg;
        for (int k = 0; k < deg; ++k) {
            uint64_t h = static_cast<uint64_t>(base + k + 1);
            uint64_t s = h * 6364136223846793005ULL + 1442695040888963407ULL;
            to_ptr[base + k] = static_cast<int32_t>((s >> 16) % static_cast<uint64_t>(v_count));
            w_ptr[base + k] = static_cast<int32_t>(1 + ((s >> 33) % 1000ULL));
        }
    }
    d_ptr[0] = 0;

    int h_len = 1;
    hd[0] = 0;
    hn[0] = 0;

    while (h_len > 0) {
        int64_t d = hd[0];
        int u = hn[0];
        --h_len;
        if (h_len > 0) {
            int64_t ld = hd[h_len];
            int32_t ln = hn[h_len];
            int idx = 0;
            for (;;) {
                int c = (idx << 2) + 1;
                if (c >= h_len) break;
                int best = c;
                int64_t best_d = hd[c];
                int c_end = c + 4;
                if (c_end > h_len) c_end = h_len;
                for (int k = c + 1; k < c_end; ++k) {
                    int64_t kd = hd[k];
                    if (kd < best_d) {
                        best_d = kd;
                        best = k;
                    }
                }
                if (ld <= best_d) break;
                hd[idx] = best_d;
                hn[idx] = hn[best];
                idx = best;
            }
            hd[idx] = ld;
            hn[idx] = ln;
        }

        if (d > d_ptr[u]) continue;

        int base = u * deg;
        for (int k = 0; k < deg; ++k) {
            int v = to_ptr[base + k];
            int64_t nd = d + w_ptr[base + k];
            if (nd < d_ptr[v]) {
                d_ptr[v] = nd;
                int pos = h_len++;
                while (pos > 0) {
                    int p = (pos - 1) >> 2;
                    if (hd[p] <= nd) break;
                    hd[pos] = hd[p];
                    hn[pos] = hn[p];
                    pos = p;
                }
                hd[pos] = nd;
                hn[pos] = static_cast<int32_t>(v);
            }
        }
    }

    int64_t reachable = 0, total_dist = 0;
    for (int i = 0; i < v_count; ++i) {
        if (d_ptr[i] < inf) {
            ++reachable;
            total_dist += d_ptr[i];
        }
    }
    std::printf("%lld %lld\n", static_cast<long long>(reachable), static_cast<long long>(total_dist));
    return 0;
}
```

</details>

<details>
<summary>Rust (Idiomatic)</summary>

```rust
use std::cmp::Reverse;
use std::collections::BinaryHeap;

struct Edge {
    to: usize,
    weight: i64,
}

fn main() {
    let v_count: usize = 100_000;
    let deg: usize = 6;
    let inf: i64 = 1_000_000_000_000_000;

    let mut adj: Vec<Vec<Edge>> = Vec::with_capacity(v_count);
    for u in 0..v_count {
        let mut edges = Vec::with_capacity(deg);
        for k in 0..deg {
            let h = (u * deg + k + 1) as u64;
            let s = h.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
            let to = ((s >> 16) % v_count as u64) as usize;
            let weight = (1 + ((s >> 33) % 1000)) as i64;
            edges.push(Edge { to, weight });
        }
        adj.push(edges);
    }

    let mut dist = vec![inf; v_count];
    dist[0] = 0;

    let mut pq: BinaryHeap<Reverse<(i64, usize)>> = BinaryHeap::new();
    pq.push(Reverse((0, 0)));

    while let Some(Reverse((d, u))) = pq.pop() {
        if d > dist[u] {
            continue;
        }
        for e in &adj[u] {
            let nd = d + e.weight;
            if nd < dist[e.to] {
                dist[e.to] = nd;
                pq.push(Reverse((nd, e.to)));
            }
        }
    }

    let mut reachable: i64 = 0;
    let mut total_dist: i64 = 0;
    for &d in &dist {
        if d < inf {
            reachable += 1;
            total_dist += d;
        }
    }
    println!("{} {}", reachable, total_dist);
}
```

</details>

<details>
<summary>Rust (Super-Optimized)</summary>

```rust
fn main() {
    let v_count: usize = 100_000;
    let deg: usize = 6;
    let e_count: usize = v_count * deg;
    let inf: i64 = 1_000_000_000_000_000;

    let mut edge_to = vec![0i32; e_count];
    let mut edge_w = vec![0i32; e_count];
    let mut dist = vec![inf; v_count];
    let mut h_dist = vec![0i64; e_count];
    let mut h_node = vec![0i32; e_count];

    for u in 0..v_count {
        let base = u * deg;
        for k in 0..deg {
            let h = (base + k + 1) as u64;
            let s = h.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
            edge_to[base + k] = ((s >> 16) % v_count as u64) as i32;
            edge_w[base + k] = (1 + ((s >> 33) % 1000)) as i32;
        }
    }
    dist[0] = 0;

    let mut h_len: usize = 1;
    h_dist[0] = 0;
    h_node[0] = 0;

    unsafe {
        while h_len > 0 {
            let d = *h_dist.get_unchecked(0);
            let u = *h_node.get_unchecked(0) as usize;
            h_len -= 1;
            if h_len > 0 {
                let ld = *h_dist.get_unchecked(h_len);
                let ln = *h_node.get_unchecked(h_len);
                let mut idx = 0usize;
                loop {
                    let c = (idx << 2) + 1;
                    if c >= h_len {
                        break;
                    }
                    let mut best = c;
                    let mut best_d = *h_dist.get_unchecked(c);
                    let c_end = (c + 4).min(h_len);
                    for k in (c + 1)..c_end {
                        let kd = *h_dist.get_unchecked(k);
                        if kd < best_d {
                            best_d = kd;
                            best = k;
                        }
                    }
                    if ld <= best_d {
                        break;
                    }
                    *h_dist.get_unchecked_mut(idx) = best_d;
                    *h_node.get_unchecked_mut(idx) = *h_node.get_unchecked(best);
                    idx = best;
                }
                *h_dist.get_unchecked_mut(idx) = ld;
                *h_node.get_unchecked_mut(idx) = ln;
            }

            if d > *dist.get_unchecked(u) {
                continue;
            }

            let base = u * deg;
            for k in 0..deg {
                let v = *edge_to.get_unchecked(base + k) as usize;
                let nd = d + *edge_w.get_unchecked(base + k) as i64;
                if nd < *dist.get_unchecked(v) {
                    *dist.get_unchecked_mut(v) = nd;
                    let mut pos = h_len;
                    h_len += 1;
                    while pos > 0 {
                        let p = (pos - 1) >> 2;
                        if *h_dist.get_unchecked(p) <= nd {
                            break;
                        }
                        *h_dist.get_unchecked_mut(pos) = *h_dist.get_unchecked(p);
                        *h_node.get_unchecked_mut(pos) = *h_node.get_unchecked(p);
                        pos = p;
                    }
                    *h_dist.get_unchecked_mut(pos) = nd;
                    *h_node.get_unchecked_mut(pos) = v as i32;
                }
            }
        }
    }

    let mut reachable: i64 = 0;
    let mut total_dist: i64 = 0;
    for &d in &dist {
        if d < inf {
            reachable += 1;
            total_dist += d;
        }
    }
    println!("{} {}", reachable, total_dist);
}
```

</details>

### `08_sha256`

<details>
<summary>Ocean (Idiomatic)</summary>

```ocean
package main;
import "io";

func rotr(x u32, n u32) u32 {
    return (x >> n) | (x << (32 - n));
}

func main() {
    k := [64]u32{
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    };

    size := 33554432; // 32 MiB
    totalSize := size + 64; // exact multiple of 64 + 1 padding block
    data := [totalSize]u8;
    for (i := 0; i < size; i++) {
        data[i] = ((i * 31 + 17) & 255)->u8;
    }
    // SHA-256 padding for 32 MiB (already a multiple of 64 bytes)
    data[size] = 0x80;
    bitLen: uint = size->uint * 8;
    for (i := 0; i < 8; i++) {
        data[totalSize - 1 - i] = ((bitLen >> (i * 8)->uint) & 255)->u8;
    }

    h0: u32 = 0x6a09e667;
    h1: u32 = 0xbb67ae85;
    h2: u32 = 0x3c6ef372;
    h3: u32 = 0xa54ff53a;
    h4: u32 = 0x510e527f;
    h5: u32 = 0x9b05688c;
    h6: u32 = 0x1f83d9ab;
    h7: u32 = 0x5be0cd19;

    w: [64]u32;
    for (off := 0; off < totalSize; off += 64) {
        for (i := 0; i < 16; i++) {
            idx := off + i * 4;
            w[i] = ((data[idx]->u32) << 24) |
                   ((data[idx + 1]->u32) << 16) |
                   ((data[idx + 2]->u32) << 8) |
                   (data[idx + 3]->u32);
        }
        for (i := 16; i < 64; i++) {
            s0 := rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            s1 := rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        a := h0; b := h1; c := h2; d := h3;
        e := h4; f := h5; g := h6; h := h7;

        for (i := 0; i < 64; i++) {
            s1 := rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            ch := (e & f) ^ ((~e) & g);
            temp1 := h + s1 + ch + k[i] + w[i];
            s0 := rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            maj := (a & b) ^ (a & c) ^ (b & c);
            temp2 := s0 + maj;

            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        h0 += a; h1 += b; h2 += c; h3 += d;
        h4 += e; h5 += f; h6 += g; h7 += h;
    }

    hexChars := "0123456789abcdef";
    out: [64]i8;
    hs := [8]u32{h0, h1, h2, h3, h4, h5, h6, h7};
    for (i := 0; i < 8; i++) {
        v := hs[i];
        for (j := 0; j < 8; j++) {
            nib := ((v >> ((7 - j) * 4)->u32) & 15)->int;
            out[i * 8 + j] = hexChars[nib];
        }
    }
    io.Println(out[:]->string).unwrap();
}
```

</details>

<details>
<summary>Ocean (Super-Optimized)</summary>

```ocean
package main;
import "io";

extern *void malloc(uint size);
extern *void memset(*void ptr, i32 val, uint size);
extern void free(*void ptr);

func main() {
    k := [64]u32{
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
    };

    size := 33554432;
    totalSize := size + 64;
    mem := extern.malloc(totalSize->uint);
    data := mem->(buffer<u8>);

    for (i := 0; i < size; i++) {
        data[i] = ((i * 31 + 17) & 255)->u8;
    }
    extern.memset((mem->int + size)->(*void), 0, 64);
    data[size] = 0x80;
    bitLen: uint = size->uint * 8;
    for (i := 0; i < 8; i++) {
        data[totalSize - 1 - i] = ((bitLen >> (i * 8)->uint) & 255)->u8;
    }

    h0: u32 = 0x6a09e667;
    h1: u32 = 0xbb67ae85;
    h2: u32 = 0x3c6ef372;
    h3: u32 = 0xa54ff53a;
    h4: u32 = 0x510e527f;
    h5: u32 = 0x9b05688c;
    h6: u32 = 0x1f83d9ab;
    h7: u32 = 0x5be0cd19;

    wBuf: buffer<u32, 16>;
    kBuf := k.data;

    for (off := 0; off < totalSize; off += 64) {
        for (i := 0; i < 16; i++) {
            idx := off + (i << 2);
            wBuf[i] = ((data[idx]->u32) << 24) |
                      ((data[idx + 1]->u32) << 16) |
                      ((data[idx + 2]->u32) << 8) |
                      (data[idx + 3]->u32);
        }

        a := h0; b := h1; c := h2; d := h3;
        e := h4; f := h5; g := h6; h := h7;

        for (i := 0; i < 64; i += 4) {
            // Round i
            wi := wBuf[i & 15];
            if (i >= 16) {
                w15 := wBuf[(i - 15) & 15];
                w2 := wBuf[(i - 2) & 15];
                s0 := ((w15 >> 7) | (w15 << 25)) ^ ((w15 >> 18) | (w15 << 14)) ^ (w15 >> 3);
                s1 := ((w2 >> 17) | (w2 << 15)) ^ ((w2 >> 19) | (w2 << 13)) ^ (w2 >> 10);
                wi = wi + s0 + wBuf[(i - 7) & 15] + s1;
                wBuf[i & 15] = wi;
            }
            t1 := h + (((e >> 6) | (e << 26)) ^ ((e >> 11) | (e << 21)) ^ ((e >> 25) | (e << 7))) + ((e & f) ^ ((~e) & g)) + kBuf[i] + wi;
            t2 := (((a >> 2) | (a << 30)) ^ ((a >> 13) | (a << 19)) ^ ((a >> 22) | (a << 10))) + ((a & b) ^ (a & c) ^ (b & c));
            d += t1;
            h = t1 + t2;

            // Round i+1 (rotated: h, a, b, c, d, e, f, g)
            r1 := i + 1;
            wi = wBuf[r1 & 15];
            if (r1 >= 16) {
                w15 := wBuf[(r1 - 15) & 15];
                w2 := wBuf[(r1 - 2) & 15];
                s0 := ((w15 >> 7) | (w15 << 25)) ^ ((w15 >> 18) | (w15 << 14)) ^ (w15 >> 3);
                s1 := ((w2 >> 17) | (w2 << 15)) ^ ((w2 >> 19) | (w2 << 13)) ^ (w2 >> 10);
                wi = wi + s0 + wBuf[(r1 - 7) & 15] + s1;
                wBuf[r1 & 15] = wi;
            }
            t1 = g + (((d >> 6) | (d << 26)) ^ ((d >> 11) | (d << 21)) ^ ((d >> 25) | (d << 7))) + ((d & e) ^ ((~d) & f)) + kBuf[r1] + wi;
            t2 = (((h >> 2) | (h << 30)) ^ ((h >> 13) | (h << 19)) ^ ((h >> 22) | (h << 10))) + ((h & a) ^ (h & b) ^ (a & b));
            c += t1;
            g = t1 + t2;

            // Round i+2 (rotated: g, h, a, b, c, d, e, f)
            r2 := i + 2;
            wi = wBuf[r2 & 15];
            if (r2 >= 16) {
                w15 := wBuf[(r2 - 15) & 15];
                w2 := wBuf[(r2 - 2) & 15];
                s0 := ((w15 >> 7) | (w15 << 25)) ^ ((w15 >> 18) | (w15 << 14)) ^ (w15 >> 3);
                s1 := ((w2 >> 17) | (w2 << 15)) ^ ((w2 >> 19) | (w2 << 13)) ^ (w2 >> 10);
                wi = wi + s0 + wBuf[(r2 - 7) & 15] + s1;
                wBuf[r2 & 15] = wi;
            }
            t1 = f + (((c >> 6) | (c << 26)) ^ ((c >> 11) | (c << 21)) ^ ((c >> 25) | (c << 7))) + ((c & d) ^ ((~c) & e)) + kBuf[r2] + wi;
            t2 = (((g >> 2) | (g << 30)) ^ ((g >> 13) | (g << 19)) ^ ((g >> 22) | (g << 10))) + ((g & h) ^ (g & a) ^ (h & a));
            b += t1;
            f = t1 + t2;

            // Round i+3 (rotated: f, g, h, a, b, c, d, e)
            r3 := i + 3;
            wi = wBuf[r3 & 15];
            if (r3 >= 16) {
                w15 := wBuf[(r3 - 15) & 15];
                w2 := wBuf[(r3 - 2) & 15];
                s0 := ((w15 >> 7) | (w15 << 25)) ^ ((w15 >> 18) | (w15 << 14)) ^ (w15 >> 3);
                s1 := ((w2 >> 17) | (w2 << 15)) ^ ((w2 >> 19) | (w2 << 13)) ^ (w2 >> 10);
                wi = wi + s0 + wBuf[(r3 - 7) & 15] + s1;
                wBuf[r3 & 15] = wi;
            }
            t1 = e + (((b >> 6) | (b << 26)) ^ ((b >> 11) | (b << 21)) ^ ((b >> 25) | (b << 7))) + ((b & c) ^ ((~b) & d)) + kBuf[r3] + wi;
            t2 = (((f >> 2) | (f << 30)) ^ ((f >> 13) | (f << 19)) ^ ((f >> 22) | (f << 10))) + ((f & g) ^ (f & h) ^ (g & h));
            a += t1;
            e = t1 + t2;

            // Rotate (a,b,c,d,e,f,g,h) <- (e,f,g,h,a,b,c,d)
            ta := a; tb := b; tc := c; td := d;
            a = e; b = f; c = g; d = h;
            e = ta; f = tb; g = tc; h = td;
        }

        h0 += a; h1 += b; h2 += c; h3 += d;
        h4 += e; h5 += f; h6 += g; h7 += h;
    }

    extern.free(mem);
    hexChars := "0123456789abcdef";
    out: [64]i8;
    hs := [8]u32{h0, h1, h2, h3, h4, h5, h6, h7};
    for (i := 0; i < 8; i++) {
        v := hs[i];
        for (j := 0; j < 8; j++) {
            nib := ((v >> ((7 - j) * 4)->u32) & 15)->int;
            out[i * 8 + j] = hexChars[nib];
        }
    }
    io.Println(out[:]->string).unwrap();
}
```

</details>

<details>
<summary>C (Idiomatic)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static inline uint32_t rotr(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32 - n));
}

int main(void) {
    const size_t size = 33554432;
    const size_t total_size = size + 64;
    uint8_t *data = calloc(total_size, 1);
    if (!data) return 1;

    for (size_t i = 0; i < size; i++) {
        data[i] = (uint8_t)((i * 31 + 17) & 255);
    }
    data[size] = 0x80;
    uint64_t bit_len = (uint64_t)size * 8;
    for (int i = 0; i < 8; i++) {
        data[total_size - 1 - i] = (uint8_t)((bit_len >> (i * 8)) & 255);
    }

    uint32_t h0 = 0x6a09e667, h1 = 0xbb67ae85, h2 = 0x3c6ef372, h3 = 0xa54ff53a;
    uint32_t h4 = 0x510e527f, h5 = 0x9b05688c, h6 = 0x1f83d9ab, h7 = 0x5be0cd19;

    uint32_t w[64];
    for (size_t off = 0; off < total_size; off += 64) {
        for (int i = 0; i < 16; i++) {
            size_t idx = off + (size_t)i * 4;
            w[i] = ((uint32_t)data[idx] << 24) |
                   ((uint32_t)data[idx + 1] << 16) |
                   ((uint32_t)data[idx + 2] << 8) |
                   (uint32_t)data[idx + 3];
        }
        for (int i = 16; i < 64; i++) {
            uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = h0, b = h1, c = h2, d = h3;
        uint32_t e = h4, f = h5, g = h6, h = h7;

        for (int i = 0; i < 64; i++) {
            uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + s1 + ch + K[i] + w[i];
            uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = s0 + maj;

            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        h0 += a; h1 += b; h2 += c; h3 += d;
        h4 += e; h5 += f; h6 += g; h7 += h;
    }

    free(data);
    printf("%08x%08x%08x%08x%08x%08x%08x%08x\n", h0, h1, h2, h3, h4, h5, h6, h7);
    return 0;
}
```

</details>

<details>
<summary>C (Super-Optimized)</summary>

```c
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))
#define SIG0(x) (ROTR(x, 7) ^ ROTR(x, 18) ^ ((x) >> 3))
#define SIG1(x) (ROTR(x, 17) ^ ROTR(x, 19) ^ ((x) >> 10))
#define EP0(x)  (ROTR(x, 2) ^ ROTR(x, 13) ^ ROTR(x, 22))
#define EP1(x)  (ROTR(x, 6) ^ ROTR(x, 11) ^ ROTR(x, 25))
#define CH(x,y,z)  (((x) & (y)) ^ (~(x) & (z)))
#define MAJ(x,y,z) (((x) & (y)) ^ ((x) & (z)) ^ ((y) & (z)))

#define ROUND_INIT(a,b,c,d,e,f,g,h,i) do { \
    uint32_t t1 = (h) + EP1(e) + CH(e,f,g) + K[i] + w[i]; \
    uint32_t t2 = EP0(a) + MAJ(a,b,c); \
    (d) += t1; (h) = t1 + t2; \
} while(0)

#define ROUND_EXP(a,b,c,d,e,f,g,h,i) do { \
    w[(i)&15] += SIG0(w[((i)-15)&15]) + w[((i)-7)&15] + SIG1(w[((i)-2)&15]); \
    uint32_t t1 = (h) + EP1(e) + CH(e,f,g) + K[i] + w[(i)&15]; \
    uint32_t t2 = EP0(a) + MAJ(a,b,c); \
    (d) += t1; (h) = t1 + t2; \
} while(0)

int main(void) {
    const size_t size = 33554432;
    const size_t total_size = size + 64;
    uint8_t *data = malloc(total_size);
    if (!data) return 1;

    for (size_t i = 0; i < size; i++) {
        data[i] = (uint8_t)((i * 31 + 17) & 255);
    }
    memset(data + size, 0, 64);
    data[size] = 0x80;
    uint64_t bit_len = (uint64_t)size * 8;
    for (int i = 0; i < 8; i++) {
        data[total_size - 1 - i] = (uint8_t)((bit_len >> (i * 8)) & 255);
    }

    uint32_t h0 = 0x6a09e667, h1 = 0xbb67ae85, h2 = 0x3c6ef372, h3 = 0xa54ff53a;
    uint32_t h4 = 0x510e527f, h5 = 0x9b05688c, h6 = 0x1f83d9ab, h7 = 0x5be0cd19;

    uint32_t w[16];
    for (size_t off = 0; off < total_size; off += 64) {
        const uint32_t *blk = (const uint32_t *)(data + off);
        for (int i = 0; i < 16; i++) {
            w[i] = __builtin_bswap32(blk[i]);
        }

        uint32_t a = h0, b = h1, c = h2, d = h3;
        uint32_t e = h4, f = h5, g = h6, h = h7;

        ROUND_INIT(a,b,c,d,e,f,g,h, 0); ROUND_INIT(h,a,b,c,d,e,f,g, 1);
        ROUND_INIT(g,h,a,b,c,d,e,f, 2); ROUND_INIT(f,g,h,a,b,c,d,e, 3);
        ROUND_INIT(e,f,g,h,a,b,c,d, 4); ROUND_INIT(d,e,f,g,h,a,b,c, 5);
        ROUND_INIT(c,d,e,f,g,h,a,b, 6); ROUND_INIT(b,c,d,e,f,g,h,a, 7);
        ROUND_INIT(a,b,c,d,e,f,g,h, 8); ROUND_INIT(h,a,b,c,d,e,f,g, 9);
        ROUND_INIT(g,h,a,b,c,d,e,f,10); ROUND_INIT(f,g,h,a,b,c,d,e,11);
        ROUND_INIT(e,f,g,h,a,b,c,d,12); ROUND_INIT(d,e,f,g,h,a,b,c,13);
        ROUND_INIT(c,d,e,f,g,h,a,b,14); ROUND_INIT(b,c,d,e,f,g,h,a,15);

        for (int i = 16; i < 64; i += 8) {
            ROUND_EXP(a,b,c,d,e,f,g,h,i+0); ROUND_EXP(h,a,b,c,d,e,f,g,i+1);
            ROUND_EXP(g,h,a,b,c,d,e,f,i+2); ROUND_EXP(f,g,h,a,b,c,d,e,i+3);
            ROUND_EXP(e,f,g,h,a,b,c,d,i+4); ROUND_EXP(d,e,f,g,h,a,b,c,i+5);
            ROUND_EXP(c,d,e,f,g,h,a,b,i+6); ROUND_EXP(b,c,d,e,f,g,h,a,i+7);
        }

        h0 += a; h1 += b; h2 += c; h3 += d;
        h4 += e; h5 += f; h6 += g; h7 += h;
    }

    free(data);
    printf("%08x%08x%08x%08x%08x%08x%08x%08x\n", h0, h1, h2, h3, h4, h5, h6, h7);
    return 0;
}
```

</details>

<details>
<summary>C++ (Idiomatic)</summary>

```cpp
#include <array>
#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

static constexpr std::array<uint32_t, 64> K = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

int main() {
    constexpr size_t size = 33554432;
    constexpr size_t total_size = size + 64;
    std::vector<uint8_t> data(total_size, 0);

    for (size_t i = 0; i < size; ++i) {
        data[i] = static_cast<uint8_t>((i * 31 + 17) & 255);
    }
    data[size] = 0x80;
    uint64_t bit_len = static_cast<uint64_t>(size) * 8;
    for (int i = 0; i < 8; ++i) {
        data[total_size - 1 - i] = static_cast<uint8_t>((bit_len >> (i * 8)) & 255);
    }

    std::array<uint32_t, 8> H = {
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
    };

    std::array<uint32_t, 64> w{};
    for (size_t off = 0; off < total_size; off += 64) {
        for (int i = 0; i < 16; ++i) {
            size_t idx = off + static_cast<size_t>(i) * 4;
            w[i] = (static_cast<uint32_t>(data[idx]) << 24) |
                   (static_cast<uint32_t>(data[idx + 1]) << 16) |
                   (static_cast<uint32_t>(data[idx + 2]) << 8) |
                   static_cast<uint32_t>(data[idx + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = std::rotr(w[i - 15], 7) ^ std::rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = std::rotr(w[i - 2], 17) ^ std::rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        uint32_t a = H[0], b = H[1], c = H[2], d = H[3];
        uint32_t e = H[4], f = H[5], g = H[6], h = H[7];

        for (int i = 0; i < 64; ++i) {
            uint32_t s1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + s1 + ch + K[i] + w[i];
            uint32_t s0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = s0 + maj;

            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }

        H[0] += a; H[1] += b; H[2] += c; H[3] += d;
        H[4] += e; H[5] += f; H[6] += g; H[7] += h;
    }

    std::cout << std::hex << std::setfill('0');
    for (uint32_t v : H) {
        std::cout << std::setw(8) << v;
    }
    std::cout << '\n';
    return 0;
}
```

</details>

<details>
<summary>C++ (Super-Optimized)</summary>

```cpp
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static constexpr uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static inline uint32_t sig0(uint32_t x) { return std::rotr(x, 7) ^ std::rotr(x, 18) ^ (x >> 3); }
static inline uint32_t sig1(uint32_t x) { return std::rotr(x, 17) ^ std::rotr(x, 19) ^ (x >> 10); }
static inline uint32_t ep0(uint32_t x) { return std::rotr(x, 2) ^ std::rotr(x, 13) ^ std::rotr(x, 22); }
static inline uint32_t ep1(uint32_t x) { return std::rotr(x, 6) ^ std::rotr(x, 11) ^ std::rotr(x, 25); }

static inline void round_init(uint32_t a, uint32_t b, uint32_t c, uint32_t &d,
                              uint32_t e, uint32_t f, uint32_t g, uint32_t &h,
                              const uint32_t *w, int i) {
    uint32_t t1 = h + ep1(e) + ((e & f) ^ (~e & g)) + K[i] + w[i];
    uint32_t t2 = ep0(a) + ((a & b) ^ (a & c) ^ (b & c));
    d += t1;
    h = t1 + t2;
}

static inline void round_exp(uint32_t a, uint32_t b, uint32_t c, uint32_t &d,
                             uint32_t e, uint32_t f, uint32_t g, uint32_t &h,
                             uint32_t *w, int i) {
    w[i & 15] += sig0(w[(i - 15) & 15]) + w[(i - 7) & 15] + sig1(w[(i - 2) & 15]);
    uint32_t t1 = h + ep1(e) + ((e & f) ^ (~e & g)) + K[i] + w[i & 15];
    uint32_t t2 = ep0(a) + ((a & b) ^ (a & c) ^ (b & c));
    d += t1;
    h = t1 + t2;
}

int main() {
    constexpr size_t size = 33554432;
    constexpr size_t total_size = size + 64;
    auto *data = static_cast<uint8_t *>(std::malloc(total_size));

    for (size_t i = 0; i < size; ++i) {
        data[i] = static_cast<uint8_t>((i * 31 + 17) & 255);
    }
    std::memset(data + size, 0, 64);
    data[size] = 0x80;
    uint64_t bit_len = static_cast<uint64_t>(size) * 8;
    for (int i = 0; i < 8; ++i) {
        data[total_size - 1 - i] = static_cast<uint8_t>((bit_len >> (i * 8)) & 255);
    }

    uint32_t h0 = 0x6a09e667, h1 = 0xbb67ae85, h2 = 0x3c6ef372, h3 = 0xa54ff53a;
    uint32_t h4 = 0x510e527f, h5 = 0x9b05688c, h6 = 0x1f83d9ab, h7 = 0x5be0cd19;

    uint32_t w[16];
    for (size_t off = 0; off < total_size; off += 64) {
        const auto *blk = reinterpret_cast<const uint32_t *>(data + off);
        for (int i = 0; i < 16; ++i) {
            w[i] = __builtin_bswap32(blk[i]);
        }

        uint32_t a = h0, b = h1, c = h2, d = h3;
        uint32_t e = h4, f = h5, g = h6, h = h7;

        round_init(a,b,c,d,e,f,g,h,w, 0); round_init(h,a,b,c,d,e,f,g,w, 1);
        round_init(g,h,a,b,c,d,e,f,w, 2); round_init(f,g,h,a,b,c,d,e,w, 3);
        round_init(e,f,g,h,a,b,c,d,w, 4); round_init(d,e,f,g,h,a,b,c,w, 5);
        round_init(c,d,e,f,g,h,a,b,w, 6); round_init(b,c,d,e,f,g,h,a,w, 7);
        round_init(a,b,c,d,e,f,g,h,w, 8); round_init(h,a,b,c,d,e,f,g,w, 9);
        round_init(g,h,a,b,c,d,e,f,w,10); round_init(f,g,h,a,b,c,d,e,w,11);
        round_init(e,f,g,h,a,b,c,d,w,12); round_init(d,e,f,g,h,a,b,c,w,13);
        round_init(c,d,e,f,g,h,a,b,w,14); round_init(b,c,d,e,f,g,h,a,w,15);

        for (int i = 16; i < 64; i += 8) {
            round_exp(a,b,c,d,e,f,g,h,w,i+0); round_exp(h,a,b,c,d,e,f,g,w,i+1);
            round_exp(g,h,a,b,c,d,e,f,w,i+2); round_exp(f,g,h,a,b,c,d,e,w,i+3);
            round_exp(e,f,g,h,a,b,c,d,w,i+4); round_exp(d,e,f,g,h,a,b,c,w,i+5);
            round_exp(c,d,e,f,g,h,a,b,w,i+6); round_exp(b,c,d,e,f,g,h,a,w,i+7);
        }

        h0 += a; h1 += b; h2 += c; h3 += d;
        h4 += e; h5 += f; h6 += g; h7 += h;
    }

    std::free(data);
    std::printf("%08x%08x%08x%08x%08x%08x%08x%08x\n", h0, h1, h2, h3, h4, h5, h6, h7);
    return 0;
}
```

</details>

<details>
<summary>Rust (Idiomatic)</summary>

```rust
const K: [u32; 64] = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

fn main() {
    let size: usize = 33_554_432;
    let total_size = size + 64;
    let mut data = vec![0u8; total_size];

    for i in 0..size {
        data[i] = ((i * 31 + 17) & 255) as u8;
    }
    data[size] = 0x80;
    let bit_len = (size as u64) * 8;
    data[total_size - 8..total_size].copy_from_slice(&bit_len.to_be_bytes());

    let mut h: [u32; 8] = [
        0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
        0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19,
    ];

    let mut w = [0u32; 64];
    for chunk in data.chunks_exact(64) {
        for i in 0..16 {
            w[i] = u32::from_be_bytes([
                chunk[i * 4],
                chunk[i * 4 + 1],
                chunk[i * 4 + 2],
                chunk[i * 4 + 3],
            ]);
        }
        for i in 16..64 {
            let s0 = w[i - 15].rotate_right(7) ^ w[i - 15].rotate_right(18) ^ (w[i - 15] >> 3);
            let s1 = w[i - 2].rotate_right(17) ^ w[i - 2].rotate_right(19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16].wrapping_add(s0).wrapping_add(w[i - 7]).wrapping_add(s1);
        }

        let [mut a, mut b, mut c, mut d, mut e, mut f, mut g, mut hh] = h;
        for i in 0..64 {
            let s1 = e.rotate_right(6) ^ e.rotate_right(11) ^ e.rotate_right(25);
            let ch = (e & f) ^ ((!e) & g);
            let temp1 = hh.wrapping_add(s1).wrapping_add(ch).wrapping_add(K[i]).wrapping_add(w[i]);
            let s0 = a.rotate_right(2) ^ a.rotate_right(13) ^ a.rotate_right(22);
            let maj = (a & b) ^ (a & c) ^ (b & c);
            let temp2 = s0.wrapping_add(maj);

            hh = g; g = f; f = e; e = d.wrapping_add(temp1);
            d = c; c = b; b = a; a = temp1.wrapping_add(temp2);
        }

        h[0] = h[0].wrapping_add(a); h[1] = h[1].wrapping_add(b);
        h[2] = h[2].wrapping_add(c); h[3] = h[3].wrapping_add(d);
        h[4] = h[4].wrapping_add(e); h[5] = h[5].wrapping_add(f);
        h[6] = h[6].wrapping_add(g); h[7] = h[7].wrapping_add(hh);
    }

    for v in &h {
        print!("{:08x}", v);
    }
    println!();
}
```

</details>

<details>
<summary>Rust (Super-Optimized)</summary>

```rust
const K: [u32; 64] = [
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
];

#[inline(always)]
fn round_init(a: u32, b: u32, c: u32, d: &mut u32, e: u32, f: u32, g: u32, h: &mut u32, w: &[u32; 16], i: usize) {
    let ep1 = e.rotate_right(6) ^ e.rotate_right(11) ^ e.rotate_right(25);
    let ch = (e & f) ^ ((!e) & g);
    let t1 = (*h).wrapping_add(ep1).wrapping_add(ch).wrapping_add(K[i]).wrapping_add(w[i]);
    let ep0 = a.rotate_right(2) ^ a.rotate_right(13) ^ a.rotate_right(22);
    let maj = (a & b) ^ (a & c) ^ (b & c);
    *d = (*d).wrapping_add(t1);
    *h = t1.wrapping_add(ep0.wrapping_add(maj));
}

#[inline(always)]
fn round_exp(a: u32, b: u32, c: u32, d: &mut u32, e: u32, f: u32, g: u32, h: &mut u32, w: &mut [u32; 16], i: usize) {
    let w15 = w[(i - 15) & 15];
    let w2 = w[(i - 2) & 15];
    let s0 = w15.rotate_right(7) ^ w15.rotate_right(18) ^ (w15 >> 3);
    let s1 = w2.rotate_right(17) ^ w2.rotate_right(19) ^ (w2 >> 10);
    w[i & 15] = w[i & 15].wrapping_add(s0).wrapping_add(w[(i - 7) & 15]).wrapping_add(s1);
    let ep1 = e.rotate_right(6) ^ e.rotate_right(11) ^ e.rotate_right(25);
    let ch = (e & f) ^ ((!e) & g);
    let t1 = (*h).wrapping_add(ep1).wrapping_add(ch).wrapping_add(K[i]).wrapping_add(w[i & 15]);
    let ep0 = a.rotate_right(2) ^ a.rotate_right(13) ^ a.rotate_right(22);
    let maj = (a & b) ^ (a & c) ^ (b & c);
    *d = (*d).wrapping_add(t1);
    *h = t1.wrapping_add(ep0.wrapping_add(maj));
}

fn main() {
    let size: usize = 33_554_432;
    let total_size = size + 64;
    let mut data = vec![0u8; total_size];

    for i in 0..size {
        unsafe {
            *data.get_unchecked_mut(i) = ((i * 31 + 17) & 255) as u8;
        }
    }
    data[size] = 0x80;
    let bit_len = (size as u64) * 8;
    data[total_size - 8..total_size].copy_from_slice(&bit_len.to_be_bytes());

    let mut h0: u32 = 0x6a09e667; let mut h1: u32 = 0xbb67ae85;
    let mut h2: u32 = 0x3c6ef372; let mut h3: u32 = 0xa54ff53a;
    let mut h4: u32 = 0x510e527f; let mut h5: u32 = 0x9b05688c;
    let mut h6: u32 = 0x1f83d9ab; let mut h7: u32 = 0x5be0cd19;

    let mut w = [0u32; 16];
    for chunk in data.chunks_exact(64) {
        let ptr = chunk.as_ptr() as *const u32;
        unsafe {
            for i in 0..16 {
                w[i] = u32::from_be(ptr.add(i).read_unaligned());
            }
        }

        let (mut a, mut b, mut c, mut d) = (h0, h1, h2, h3);
        let (mut e, mut f, mut g, mut h) = (h4, h5, h6, h7);

        round_init(a,b,c,&mut d,e,f,g,&mut h,&w, 0); round_init(h,a,b,&mut c,d,e,f,&mut g,&w, 1);
        round_init(g,h,a,&mut b,c,d,e,&mut f,&w, 2); round_init(f,g,h,&mut a,b,c,d,&mut e,&w, 3);
        round_init(e,f,g,&mut h,a,b,c,&mut d,&w, 4); round_init(d,e,f,&mut g,h,a,b,&mut c,&w, 5);
        round_init(c,d,e,&mut f,g,h,a,&mut b,&w, 6); round_init(b,c,d,&mut e,f,g,h,&mut a,&w, 7);
        round_init(a,b,c,&mut d,e,f,g,&mut h,&w, 8); round_init(h,a,b,&mut c,d,e,f,&mut g,&w, 9);
        round_init(g,h,a,&mut b,c,d,e,&mut f,&w,10); round_init(f,g,h,&mut a,b,c,d,&mut e,&w,11);
        round_init(e,f,g,&mut h,a,b,c,&mut d,&w,12); round_init(d,e,f,&mut g,h,a,b,&mut c,&w,13);
        round_init(c,d,e,&mut f,g,h,a,&mut b,&w,14); round_init(b,c,d,&mut e,f,g,h,&mut a,&w,15);

        let mut i = 16;
        while i < 64 {
            round_exp(a,b,c,&mut d,e,f,g,&mut h,&mut w,i+0); round_exp(h,a,b,&mut c,d,e,f,&mut g,&mut w,i+1);
            round_exp(g,h,a,&mut b,c,d,e,&mut f,&mut w,i+2); round_exp(f,g,h,&mut a,b,c,d,&mut e,&mut w,i+3);
            round_exp(e,f,g,&mut h,a,b,c,&mut d,&mut w,i+4); round_exp(d,e,f,&mut g,h,a,b,&mut c,&mut w,i+5);
            round_exp(c,d,e,&mut f,g,h,a,&mut b,&mut w,i+6); round_exp(b,c,d,&mut e,f,g,h,&mut a,&mut w,i+7);
            i += 8;
        }

        h0 = h0.wrapping_add(a); h1 = h1.wrapping_add(b);
        h2 = h2.wrapping_add(c); h3 = h3.wrapping_add(d);
        h4 = h4.wrapping_add(e); h5 = h5.wrapping_add(f);
        h6 = h6.wrapping_add(g); h7 = h7.wrapping_add(h);
    }

    println!("{:08x}{:08x}{:08x}{:08x}{:08x}{:08x}{:08x}{:08x}", h0, h1, h2, h3, h4, h5, h6, h7);
}
```

</details>
