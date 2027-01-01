#include <llvm-c/Target.h>
#include <llvm/ExecutionEngine/Orc/AbsoluteSymbols.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/ManagedStatic.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/ExecutionEngine/Orc/Mangling.h>

#include <jank/c_api.h>
#include <jank/c_api/util.hpp>
#include <jank/util/try.hpp>
#include <jank/runtime/context.hpp>
#include <jank/aot/resource.hpp>
#include <jank/util/environment.hpp>
#include <jank/util/fmt/print.hpp>
#include <jank/environment/check_health.hpp>

#include <jank/compiler_native.hpp>
#include <clojure/string_native.hpp>

using jank::c_api::guard;
using jank::c_api::guard_void;

extern "C"
{
  void jank_init_base();

  void jank_process_init_ctx(jank_init_context_t const * const init_ctx)
  {
    if(init_ctx->resource_dir_override)
    {
      jank::util::resource_dir_override = init_ctx->resource_dir_override;
    }
    if(init_ctx->include_dirs)
    {
      for(jank::usize i{}; i < init_ctx->include_dirs_size; ++i)
      {
        jank::util::cli::opts.include_dirs.emplace_back(init_ctx->include_dirs[i]);
      }
    }
  }

  void jank_set_eagerness(bool const eager)
  {
    guard_void([&]() {
      jank::util::cli::opts.eagerness = eager ? jank::util::cli::compilation_eagerness::eager
                                              : jank::util::cli::compilation_eagerness::lazy;
    });
  }

  void jank_init_dynamic_unbounded(jank_init_context_t const * const init_ctx)
  {
    jank_init_base();

    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmParser();
    llvm::InitializeNativeTargetAsmPrinter();

    /* This guard needs to come AFTER we initialize LLVM. If we have it before, we'll be
     * unable to catch some exceptions thrown by JIT-compiled frames. */
    guard_void([=]() {
      if(init_ctx->pch_data)
      {
        jank::aot::register_resource("incremental.pch",
                                     { init_ctx->pch_data, init_ctx->pch_data_size });
      }
      if(init_ctx->initalize_default_runtime_context)
      {
        jank::runtime::__rt_ctx = new(UseGC) jank::runtime::context{};
      }
    });
  }

  void jank_shutdown_dynamic_unbounded(jank_init_context_t const * const init_ctx)
  {
    guard_void([=]() {
      llvm::llvm_shutdown_obj const Y{};
      /* TODO: Tear down RT context. Stop all background threads. */
      if(init_ctx->report_errors_before_shutdown && jank_error_occurred())
      {
        jank_error_report(jank_error_borrow());
      }
    });
  }

  int jank_init_dynamic_bounded(int const argc,
                                char const ** const argv,
                                jank_init_context_t const * const init_ctx,
                                int (*fn)(int const, char const ** const))
  {
    jank_init_base();

    llvm::llvm_shutdown_obj const Y{};

    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmParser();
    llvm::InitializeNativeTargetAsmPrinter();

    /* This guard needs to come AFTER we initialize LLVM. If we have it before, we'll be
     * unable to catch some exceptions thrown by JIT-compiled frames. */
    auto const ret{ guard(
      [=]() -> int {
        if(init_ctx->pch_data)
        {
          jank::aot::register_resource("incremental.pch",
                                       { init_ctx->pch_data, init_ctx->pch_data_size });
        }
        if(init_ctx->initalize_default_runtime_context)
        {
          jank::runtime::__rt_ctx = new(UseGC) jank::runtime::context{};
        }

        return fn(argc, argv);
      },
      1) };

    if(init_ctx->report_errors_before_shutdown && jank_error_occurred())
    {
      jank_error_report(jank_error_borrow());
    }

    return ret;
  }

  bool jank_check_health()
  {
    return guard([&]() -> bool { return jank::environment::check_health(); }, false);
  }
}
