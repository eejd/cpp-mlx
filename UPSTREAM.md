# Work carried on `local` that is not in ml-explore/mlx

`local` is the upstream release tag the newest `v<base>-local<NN>` tag names, plus the commits
below. `main` mirrors `ml-explore/mlx` `main` (fast-forward only).

Release base: `v0.33.0` (`Source: ml-explore/mlx@e3bfb83227c593f289824ee011d1e13e1f44ceb7`),
merged into `local` with `git merge --no-ff`.

| What | Source | Status (at v0.33.0) |
|---|---|---|
| config does not cache a caller's default (only values read from the environment are cached; allocation-free single lookup per `get`) | eejd | **kept**: upstream v0.33.0 `get_cached` still caches whatever `get` returns, including the caller's default (e.g. `gated_delta_chunk_size(T)` is pinned by whichever call ran first). Reproducers: C++ "test config default is not cached", python `test_default_is_not_cached`; tracked in eejd/cpp-mlx#1; not posted upstream |
| config environment is read once; update overrides env (first-read semantics) | eejd | **kept**: C++ "test config environment is read once and update wins" |
| `ScopedUpdate` copy assignment deleted | eejd | **kept**: upstream v0.33.0 `mlx/config.h` declares no `operator=`; the copy constructor is still declared |
| tests: matmul-verified and linalg checks run with `MLX_ENABLE_TF32` 0 and 1, tolerances matched to each format; Metal test that the setting selects the reduced-precision route | eejd | **kept** (`tests/linalg_tests.cpp` merged with upstream's `lu_factor` `data_size` check) |
| docs: runtime precision control via `mx.config` | eejd | **kept** (`docs/src/usage/precision.rst` carries both the fork's TF32 section and upstream's `MLX_ENABLE_INT8_QMM` section) |
| config thread cache with generation invalidation (`get_cached`, `clear_cached_configs`) | upstream `ml-explore/mlx` v0.33.0 | upstream; the fork's `config.cpp` keeps this API and reconciles it with the global store above |

Retired from `local` at v0.33.0: the fork's single-lookup `config::get` rewrite (eejd, `4d6a7cae`)
is superseded by upstream's thread cache; the fork keeps its transparent-hash global store with
the no-default-caching rule on top of it.

Retired from `local` at v0.32.5: the `mx.config` / `mlx::core::config` module backport of `ml-explore/mlx#4647` (contained in v0.32.5, as are the `mx.config.scoped_update` conversion of `test_conv` / `test_fast_gated_delta` and the `MLX_CUDA_USE_CUDNN_SDPA=0` handling; upstream's call sites were taken as-is).
Retired from `local` at v0.32.4: the macOS 27 SDK NAX cooperative-tensor build fix
(`ml-explore/mlx#4594`, merged upstream and contained in v0.32.4).

Pre-rebase tip (base v0.32.3): tag `archive/local-pre-rebase-78e357d` (branch `macports/v0.32.3` is stale, kept for history).
Tags: `v0.32.4-local01` (superseded: config cached the first caller's default), `v0.32.4-local02` (superseded by the single-lookup rewrite) `v0.32.4-local03`, and `v0.32.5-local01` (merge of upstream v0.32.5 into `local`; history retained).
`archive/local-unmerged-branch-82afd34`: the `local` branch ref as first pushed, which did not match the `local01` tag.
