// Copyright © 2026 Apple Inc.

#include "doctest/doctest.h"

#include <cstdlib>
#include <future>
#include <string>
#include <thread>

#include "mlx/backend/metal/metal.h"
#include "mlx/config.h"
#include "mlx/fast.h"
#include "mlx/mlx.h"

using namespace mlx::core;

namespace {

std::string handler_name;
int handler_default;

int test_config_handler(const char* name, int default_val) {
  handler_name = name;
  handler_default = default_val;
  return 42;
}

class ConfigHandlerReset {
 public:
  ~ConfigHandlerReset() {
    config::register_config_handler(nullptr);
  }
};

} // namespace

TEST_CASE("test scoped config update") {
  constexpr auto name = "MLX_TEST_SCOPED_CONFIG_UPDATE";
  config::update(name, 1);
  CHECK_EQ(config::get(name, 0), 1);

  {
    auto outer = config::scoped_update({{name, 2}});
    CHECK_EQ(config::get(name, 0), 2);

    {
      auto inner = config::scoped_update({{name, 3}});
      CHECK_EQ(config::get(name, 0), 3);
    }

    CHECK_EQ(config::get(name, 0), 2);
  }

  CHECK_EQ(config::get(name, 0), 1);
}

TEST_CASE("test config default is not cached") {
  // The default can depend on the call site (e.g. the gated-delta chunk size
  // depends on the sequence length); the first caller's default must not
  // become the value every later caller sees.
  constexpr auto name = "MLX_TEST_CONFIG_DEFAULT_NOT_CACHED";
  CHECK_EQ(config::get(name, 1), 1);
  CHECK_EQ(config::get(name, 8), 8);
  CHECK_EQ(config::get(name, 16), 16);

  // An explicit update still wins over every default.
  config::update(name, 5);
  CHECK_EQ(config::get(name, 1), 5);
  CHECK_EQ(config::get(name, 8), 5);
}

TEST_CASE("test config unset name cached through get_cached sees a later update") {
  // An unset name is cached as unset, so each call applies its own default and
  // none is stored; an update after that must still reach the cached slot.
  constexpr auto name = "MLX_TEST_CONFIG_CACHED_UNSET";
  CHECK_EQ(config::get_cached(config::MLX_MAX_OPS_PER_BUFFER, name, 1), 1);
  CHECK_EQ(config::get_cached(config::MLX_MAX_OPS_PER_BUFFER, name, 8), 8);
  config::update(name, 5);
  CHECK_EQ(config::get_cached(config::MLX_MAX_OPS_PER_BUFFER, name, 8), 5);
  config::clear_cached_configs();
}

TEST_CASE("test config environment is read once and update wins") {
  constexpr auto name = "MLX_TEST_CONFIG_ENV_ONCE";
  setenv(name, "13", 1);
  CHECK_EQ(config::get(name, 0), 13);
  // First-read semantics: a later change of the environment is not seen.
  setenv(name, "14", 1);
  CHECK_EQ(config::get(name, 0), 13);
  // An update overrides the environment value, and the default never applies.
  config::update(name, 2);
  CHECK_EQ(config::get(name, 99), 2);
  unsetenv(name);
}

TEST_CASE("test config handler") {
  ConfigHandlerReset reset;
  config::update("MLX_TEST_CONFIG_HANDLER", 1);
  config::register_config_handler(test_config_handler);

  CHECK_EQ(config::get("MLX_TEST_CONFIG_HANDLER", 7), 42);
  CHECK_EQ(handler_name, "MLX_TEST_CONFIG_HANDLER");
  CHECK_EQ(handler_default, 7);
}

namespace {

template <typename Read>
std::pair<int, int> read_around_update(Read read, auto update) {
  std::promise<void> updated;
  std::promise<int> first_read;
  int second = 0;
  std::thread worker([&] {
    first_read.set_value(read());
    updated.get_future().wait();
    second = read();
  });
  int first = first_read.get_future().get();
  update();
  updated.set_value();
  worker.join();
  return {first, second};
}

} // namespace

TEST_CASE("test config update reaches other threads") {
  constexpr auto name = "MLX_TEST_CONFIG_UPDATE_THREADS";
  config::update(name, 1);
  auto [before, after] = read_around_update(
      [&] { return config::get(name, 0); }, [&] { config::update(name, 2); });
  CHECK_EQ(before, 1);
  CHECK_EQ(after, 2);
}

TEST_CASE("test config update reaches other threads cached configs") {
  constexpr auto name = "MLX_TEST_CONFIG_CACHED_THREADS";
  config::update(name, 1);
  auto [before, after] = read_around_update(
      [&] { return config::get_cached(config::MLX_ENABLE_TF32, name, 0); },
      [&] { config::update(name, 2); });
  CHECK_EQ(before, 1);
  CHECK_EQ(after, 2);
}

TEST_CASE("test scoped config update wins over update on another thread") {
  constexpr auto name = "MLX_TEST_SCOPED_CONFIG_OTHER_THREAD";
  config::update(name, 1);
  std::promise<void> updated;
  std::promise<int> first_read;
  int after = 0;
  std::thread worker([&] {
    auto scoped = config::scoped_update({{name, 5}});
    first_read.set_value(config::get(name, 0));
    updated.get_future().wait();
    after = config::get(name, 0);
  });
  int before = first_read.get_future().get();
  config::update(name, 2);
  updated.set_value();
  worker.join();
  CHECK_EQ(before, 5);
  CHECK_EQ(after, 5);
}

TEST_CASE("test runtime compile switch reaches a thread that read it") {
  if (!metal::is_available()) {
    return;
  }
  auto run_kernel = [](const std::string& name) {
    auto kernel = fast::metal_kernel(
        name, {"a"}, {"out"}, "out[thread_position_in_grid.x] = a[0];");
    auto out = kernel(
        {ones({1})},
        {{4}},
        {float32},
        {4, 1, 1},
        {4, 1, 1},
        {},
        std::nullopt,
        false,
        Device::gpu);
    eval(out);
  };
  constexpr auto name = "MLX_METAL_RUNTIME_COMPILE";
  config::update(name, 1);
  CHECK_NOTHROW(run_kernel("test_runtime_compile_switch_before"));
  std::thread([&] { config::update(name, 0); }).join();
  CHECK_THROWS_WITH(
      run_kernel("test_runtime_compile_switch_after"),
      doctest::Contains("runtime compilation is disabled"));
  config::update(name, 1);
}
