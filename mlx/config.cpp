// Copyright © 2026 Apple Inc.

#include "mlx/config.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <list>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>

namespace mlx::core::config {

namespace {

// One entry per setting name. `updated` is a value set with update();
// `env` is the value read from the environment on first use (first-read
// semantics; an unset variable is remembered as nullopt). The caller's default
// is never stored: it can depend on the call site, so caching it would pin the
// first caller's value for the whole process.
struct Entry {
  std::optional<int> updated;
  std::optional<int> env;
  bool env_read = false;
};

// Keyed by std::string, looked up by std::string_view (transparent hash and
// equality): a lookup allocates nothing. config::get is called on hot paths
// (once per matmul/attention evaluation), and this keeps it a single lookup.
struct StringHash {
  using is_transparent = void;
  size_t operator()(std::string_view s) const {
    return std::hash<std::string_view>{}(s);
  }
};

using Entries =
    std::unordered_map<std::string, Entry, StringHash, std::equal_to<>>;

inline auto config_get(ConfigDict& configs, const char* name) {
  for (auto it = configs.begin(); it != configs.end(); ++it) {
    if (it->first == name) {
      return it;
    }
  }
  return configs.end();
}

auto& global_configs() {
  static std::tuple<Entries, std::shared_mutex> configs_and_mtx;
  return configs_and_mtx;
}

auto& scoped_configs() {
  thread_local std::list<ConfigDict> configs;
  return configs;
}

struct CachedConfigs {
  // Outer nullopt: not looked up on this thread yet. Inner nullopt: looked up
  // and unset (the caller's default applies).
  std::array<std::optional<std::optional<int>>, NUM_CACHED_CONFIGS> values{};
  uint64_t generation{0};
};
constinit thread_local CachedConfigs thread_cached;

auto& cached_configs() {
  return thread_cached.values;
}

auto& config_handler() {
  static ConfigHandler handler = nullptr;
  return handler;
}

constinit std::atomic<uint64_t> generation{0};

void refresh_thread_cache() {
  if (auto g = generation.load(std::memory_order_relaxed);
      g != thread_cached.generation) {
    thread_cached.generation = g;
    thread_cached.values.fill({});
  }
}

// The value set by a scoped update, else by update(), else read from the
// environment. nullopt when none of them is set: the caller's default applies.
std::optional<int> lookup(const char* name) {
  // Scoped configs take precedence.
  for (auto& configs : scoped_configs()) {
    if (auto it = config_get(configs, name); it != configs.end()) {
      return it->second;
    }
  }
  // Then the global value: an update(), else the environment.
  auto& [configs, mtx] = global_configs();
  {
    std::shared_lock lock(mtx);
    if (auto it = configs.find(std::string_view(name)); it != configs.end()) {
      const Entry& e = it->second;
      if (e.updated) {
        return e.updated;
      }
      if (e.env_read) {
        return e.env;
      }
    }
  }
  // First use of this name: read the environment once.
  std::optional<int> env;
  if (const char* str = std::getenv(name)) {
    env = std::atoi(str);
  }
  std::unique_lock lock(mtx);
  Entry& e = configs[name];
  if (!e.env_read) {
    e.env = env;
    e.env_read = true;
  }
  if (e.updated) {
    return e.updated;
  }
  return e.env;
}

} // namespace

void update(const char* name, int val) {
  auto& [configs, mtx] = global_configs();
  std::unique_lock lock(mtx);
  configs[name].updated = val;
  generation.fetch_add(1, std::memory_order_relaxed);
}

int get(const char* name, int default_val) {
  // First pass to the hook.
  if (auto& handler = config_handler()) {
    return handler(name, default_val);
  }
  return lookup(name).value_or(default_val);
}

ScopedUpdate::ScopedUpdate(ConfigDict configs) {
  auto& list = scoped_configs();
  list.push_front(std::move(configs));
  it_ = list.begin();
  clear_cached_configs();
}

ScopedUpdate::ScopedUpdate(const ScopedUpdate& other) {
  auto& list = scoped_configs();
  list.push_front(*other.it_);
  it_ = list.begin();
  clear_cached_configs();
}

ScopedUpdate::~ScopedUpdate() {
  auto& list = scoped_configs();
  list.erase(it_);
  clear_cached_configs();
}

void register_config_handler(ConfigHandler handler) {
  config_handler() = handler;
}

int get_cached(CachedConfig key, const char* name, int default_val) {
  refresh_thread_cache();
  auto& cached = cached_configs()[key];
  if (!cached) {
    if (config_handler()) {
      return get(name, default_val);
    }
    // An unset name is cached as unset; the caller's default is never stored.
    cached.emplace(lookup(name));
  }
  return cached->value_or(default_val);
}

void clear_cached_configs() {
  cached_configs().fill({});
}

} // namespace mlx::core::config
