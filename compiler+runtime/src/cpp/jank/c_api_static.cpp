#include <jank/c_api.h>
#include <jank/c_api/util.hpp>
#include <jank/error/runtime.hpp>

using jank::c_api::guard;
using jank::c_api::guard_void;

extern "C"
{
  void jank_override_resource_dir(char const * const)
  {
  }

  int jank_init_dynamic_bounded(int const,
                                char const ** const,
                                jank_init_context_t const *,
                                int (*)(int const, char const ** const))
  {
    return guard(
      [&]() -> int { throw jank::error::runtime_static_feature_disabled("jank_init_dynamic"); },
      1);
  }

  void jank_init_dynamic_unbounded(jank_init_context_t const *)
  {
    guard_void(
      [&]() { throw jank::error::runtime_static_feature_disabled("jank_init_dynamic_embedded"); });
  }

  void jank_shutdown_dynamic_unbounded(jank_init_context_t const * const)
  {
    guard_void([&]() {
      throw jank::error::runtime_static_feature_disabled("jank_shutdown_dynamic_embedded");
    });
  }
}
