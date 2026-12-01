# Work carried on `local` that is not in ml-explore/mlx

`local` is the upstream release tag the newest `v<base>-local<NN>` tag names, plus the commits
below. `main` mirrors `ml-explore/mlx` `main` (fast-forward only).

| What | Source | Status |
|---|---|---|
| config does not cache a caller's default (only values read from the environment are cached; allocation-free single lookup per `get`) | eejd | **diverges from upstream**: `config.cpp` through v0.32.5 (`ml-explore/mlx#4647`) caches the first default (e.g. `gated_delta_chunk_size(T)` is pinned by whichever of decode/prefill ran first); regression `test_default_is_not_cached` (python) and "test config default is not cached" (C++); tracked in eejd/cpp-mlx#1; not posted upstream |
| `ScopedUpdate` copy assignment deleted | eejd | review fix also present in the upstream PR; still not in v0.32.5 |
| tests: matmul-verified and linalg checks run with `MLX_ENABLE_TF32` 0 and 1, tolerances matched to each format; Metal test that the setting selects the reduced-precision route | eejd | not submitted |
| docs: runtime precision control via `mx.config` | eejd | not submitted |

Retired from `local` at v0.32.5: the `mx.config` / `mlx::core::config` module backport of `ml-explore/mlx#4647` (contained in v0.32.5, as are the `mx.config.scoped_update` conversion of `test_conv` / `test_fast_gated_delta` and the `MLX_CUDA_USE_CUDNN_SDPA=0` handling; upstream's call sites were taken as-is).
Retired from `local` at v0.32.4: the macOS 27 SDK NAX cooperative-tensor build fix
(`ml-explore/mlx#4594`, merged upstream and contained in v0.32.4).

Pre-rebase tip (base v0.32.3): tag `archive/local-pre-rebase-78e357d` (branch `macports/v0.32.3` is stale, kept for history).
Tags: `v0.32.4-local01` (superseded: config cached the first caller's default), `v0.32.4-local02` (superseded by the single-lookup rewrite) `v0.32.4-local03`, and `v0.32.5-local01` (merge of upstream v0.32.5 into `local`; history retained).
`archive/local-unmerged-branch-82afd34`: the `local` branch ref as first pushed, which did not match the `local01` tag.
