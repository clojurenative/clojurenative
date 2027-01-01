#pragma once

#ifdef __cplusplus
extern "C"
{
#endif

  /***** TYPES *****
   *
   * jank uses opaque handles for object refs. They may not be valid pointers, since
   * jank uses NaN boxing. This means you should never dereference them directly or
   * try to cast them to another pointer type.
   *
   * Aside from that, jank uses fixed size numerics and you're expected to lean into this. */
  typedef void *jank_object_ref;

  typedef char jank_bool;

  typedef signed char jank_i8;
  typedef unsigned char jank_u8;

  typedef short jank_i16;
  typedef unsigned short jank_u16;

  typedef int jank_i32;
  typedef unsigned int jank_u32;

  typedef long long jank_i64;
  typedef unsigned long long jank_u64;

  typedef float jank_f32;
  typedef double jank_f64;

  typedef unsigned long long jank_uptr;
  typedef jank_uptr jank_usize;
  typedef jank_u32 jank_uhash;
  typedef jank_u8 jank_arity_flags;

  /***** ERROR HANDLING *****
   *
   * Functions which can fail never let a C++ exception escape. Instead, they record a
   * thread-local error and return a failure value.
   *
   * - NULL for functions returning a pointer or object ref
   * - Zero for numbers and booleans
   * - Nothing for void functions
   *
   * When the failure value is also a valid result, such as with numbers, check
   * `jank_error_occurred` to know if a new error occurred. A successful call does not clear
   * an existing error, so you need to check regularly. Call `jank_error_clear` before an operation
   * if you intend to check `jank_error_occurred` after it. A failing call replaces any
   * earlier error, losing track of it.
   *
   * Error tracking is thread-local. Pointers to errors must not cross thread unless the error
   * is taken and thus owned (via `jank_error_take`).
   *
   * Errors are opaque. You can only report them to see what's inside. Errors can come from a
   * jank compiler error, a thrown jank object, a C++ std::exception, or anything else which
   * was thrown. Use `jank_error_report` to print it. */
  typedef struct jank_error jank_error;

  /* Returns whether an error has occurred since the last clear. */
  jank_bool jank_error_occurred();
  /* Returns a borrowed pointer to the current thread-local error. The pointer is valid until the
   * next failing C API call on this thread, or until the next call to
   * `jank_error_clear` or `jank_error_take`. Returns NULL if there's no error. */
  jank_error const *jank_error_borrow();
  /* Returns an owned pointer to the current error, clearing the error slot at the same time.
   * This error must be freed with `jank_error_free`. Returns NULL if there's no error. */
  jank_error *jank_error_take();
  /* Clears any current error for the current thread. */
  void jank_error_clear();
  /* Frees the provided error. If the error is NULL, nothing happens. */
  void jank_error_free(jank_error *e);
  /* Prints the error, including any source snippet or stack trace, to stderr. This doesn't
   * clear or free the error. If the error is NULL, nothing happens. */
  void jank_error_report(jank_error const *e);

  /* TODO: Document and ensure thread-safety. */

  /***** INITIALIZATION *****
   *
   * jank has two different runtime modes: dynamic and static.
   *
   * In the dynamic runtime mode, we have access to the Clang/LLVM JIT runtime and we can
   * JIT compile any code. This is much heavier, in terms of binary size and dependencies, but
   * it's the most powerful. It's equivalent to having the full JVM for your Clojure program.
   *
   * In the static runtime mode, Clang/LLVM are not linked in and jank cannot JIT compile
   * anything. This ends up being lighter and faster. It's equivalent to a GraalVM native image.
   *
   * When you initialize jank, you need to choose which of these runtimes you're expecting to
   * use. If you have all of the C++ code you need, with no need to JIT compile more, go for
   * the static runtime. In fact, use the static runtime if ever you can. However, if you need
   * to JIT compile anything, you'll need the dynamic runtime.
   *
   * Finally, initialization can either be done with a bounded or unbounded init function.
   * Bounded init will initialize jank and run your provided callback and then shutdown jank
   * when your callback returns or throws. Unbounded init requires you to initialize and shutdown
   * yourself, but it means that your main thread can be off doing other things and jank doesn't
   * need to manage the lifetime of your program. This is useful when embedding jank into a game
   * engine or other existing framework. */

  typedef struct
  {
    /* jank's resource dir, ignoring the configured value. This is helpful when embedding
     * jank into an existing application, since jank may not be able to find its own resource
     * directory from the current process.
     *
     * Default: NULL.
     * Only for dynamic runtime.
     * Owned by you, not jank. Copied into the jank runtime during initialization. */
    char const *resource_dir_override;

    /* A pre-compiled header to load into the LLVM runtime.
     *
     * Default: NULL.
     * Only for dynamic runtime.
     * Owned by you, not jank. Must live for the lifetime of jank's runtime. */
    char const *pch_data;
    /* The size of the PCH data.
     *
     * Default: 0.
     * Only for dynamic runtime. */
    jank_usize pch_data_size;

    /* Additional include dirs to add to the LLVM JIT runtime.
     *
     * Default: NULL.
     * Only for dynamic runtime.
     * Owned by you, not jank. Copied into the jank runtime during initialization. */
    char const **include_dirs;
    /* The size of the array of include dirs.
     *
     * Default: 0.
     * Only for dynamic runtime. */
    jank_usize include_dirs_size;

    /* Whether to create a jank runtime context by default during initialization.
     * Generally, you want this. Only if you need some reason to defer your initialization
     * should this be false.
     *
     * Default: true. */
    bool initalize_default_runtime_context;

    /* Whether to eagerly compile functions. If this is false, JIT compiled functions won't be
     * fully compiled until they're called. This is a big win if most functions aren't going to
     * be called.
     *
     * Default: false.
     * Only for dynamic runtime. */
    bool eagerly_compile;

    /* Whether to report the last jank error before shutting down the jank runtime. With the
     * normal jank_init functions, this will happen before returning. With the embedded init
     * functions, this will happen during the call to shutdown.
     *
     * Default: true. */
    bool report_errors_before_shutdown;

  } jank_init_context_t;

  /* Initialized a jank init context, which is used to configure jank's runtime initialization.
   * This is populated with defaults for you, so you can just provide it to your preferred init
   * function if you have no further changes to make. */
  jank_init_context_t *jank_init_context_create();
  /* Cleans up the init context. This must not be done before shutting down the jank runtime. */
  void jank_init_context_free(jank_init_context_t const *);

  /* Initializes jank with a dynamic runtime. The function provided is expected to run for
   * the lifetime of the program. If you need to return execution back to some other event
   * loop, use `jank_init_dynamic_embedded` instead.
   *
   * `pch_data` can be nullptr, with `pch_size` being zero, if you want jank to use its
   * default PCH. */
  int jank_init_dynamic_bounded(int const argc,
                                char const ** const argv,
                                jank_init_context_t const *init_ctx,
                                int (*fn)(int const, char const ** const));
  /* Initializes jank with a static runtime. The function provided is expected to run for
   * the lifetime of the program. If you need to return execution back to some other event
   * loop, use `jank_init_static_embedded` instead. */
  int jank_init_static_bounded(int const argc,
                               char const ** const argv,
                               jank_init_context_t const *init_ctx,
                               int (*fn)(int const, char const ** const));

  /* Initializes jank with a dynamic runtime. Must be paired with a call to
   * `jank_shutdown_dynamic_embedded` to tear down jank/Clang/LLVM when you're done. */
  void jank_init_dynamic_unbounded(jank_init_context_t const *init_ctx);
  /* Tears down jank/Clang/LLVM. After calling this, jank is no longer initialized. */
  void jank_shutdown_dynamic_unbounded(jank_init_context_t const *init_ctx);

  /* Initializes jank with a dynamic runtime. Must be paired with a call to
   * `jank_shutdown_static_embedded` to tear down jank when you're done. */
  void jank_init_static_unbounded(jank_init_context_t const *init_ctx);
  /* Tears down jank. After calling this, jank is no longer initialized. */
  void jank_shutdown_static_unbounded(jank_init_context_t const *init_ctx);

  /* Initializes the core libraries baked into jank. This needs to be called after
   * jank initialization and before any of your own code. */
  void jank_init_core_libs();

  /***** RUNTIME CONFIGURATION *****/

  /* Configures whether or not jank eagerly compiles all functions. By default, jank is
   * not eager, which means that function JIT compilation is deferred until the first time
   * a function is called. This optimistically can drastically improve compile times, and
   * startup times, at the cost of jitteriness later if/when the functions are called for
   * the first time.
   *
   * This will override whatever you had in your jank init context. It can be changed at any
   * time and will affect any future JIT compilations. Previous JIT compilations, eager or not,
   * will not be affected. */
  void jank_set_eagerness(bool const eager);
  /* Registers an *unowned* resource. The data will not be copied and must remain alive for
   * the lifetime of the jank runtime. */
  void jank_resource_register(char const *name, char const *data, jank_usize size);
  /* Registers a jank module (namespace) which, upon requiring, will call the provided load
   * function for initialization. This allow you to easily hook in custom namespaces which
   * can be required from jank code, allowing you to do whatever you want in them. */
  void jank_module_register(char const *module, void (*fn)());

  /***** HEALTH *****/

  /* Runs the jank health check, which outputs the full health report to stdout. Returns true
   * when healthy. */
  bool jank_check_health();

  /***** EVALUATION *****/

  /* Reads the specified jank source into its parse object form. The object specified by `s` must
   * be a string. If any lexer or parser errors occur, the whole function call fails. */
  jank_object_ref jank_read_string(jank_object_ref s);
  jank_object_ref jank_read_string_c(char const * const s);

  /* Evaluates the provided parsed object form. This requires a dynamic runtime. Returns the
   * result of the evaluation. */
  jank_object_ref jank_eval(jank_object_ref o);
  /* Reads and evaluates the file at the provided path. The path must be a string. Returns the
   * value of the last expression. */
  jank_object_ref jank_eval_file(jank_object_ref path);
  jank_object_ref jank_eval_file_c(char const * const path);

  /***** MODULES *****/

  /* TODO: jank_require */
  void jank_require_c(char const * const ns);

  jank_object_ref jank_ns_intern(jank_object_ref sym);
  jank_object_ref jank_ns_intern_c(char const * const sym);

  /***** VARS *****/
  jank_object_ref jank_var_intern(jank_object_ref ns, jank_object_ref name);
  jank_object_ref jank_var_intern_c(char const * const ns, char const * const name);
  jank_object_ref jank_var_bind_root(jank_object_ref var, jank_object_ref val);
  jank_object_ref jank_var_set_dynamic(jank_object_ref var, jank_object_ref dynamic);

  /***** FUNCTION CALLS *****/
  jank_object_ref jank_call0(jank_object_ref f);
  jank_object_ref jank_call1(jank_object_ref f, jank_object_ref a1);
  jank_object_ref jank_call2(jank_object_ref f, jank_object_ref a1, jank_object_ref a2);
  jank_object_ref
  jank_call3(jank_object_ref f, jank_object_ref a1, jank_object_ref a2, jank_object_ref a3);
  jank_object_ref jank_call4(jank_object_ref f,
                             jank_object_ref a1,
                             jank_object_ref a2,
                             jank_object_ref a3,
                             jank_object_ref a4);
  jank_object_ref jank_call5(jank_object_ref f,
                             jank_object_ref a1,
                             jank_object_ref a2,
                             jank_object_ref a3,
                             jank_object_ref a4,
                             jank_object_ref a5);
  jank_object_ref jank_call6(jank_object_ref f,
                             jank_object_ref a1,
                             jank_object_ref a2,
                             jank_object_ref a3,
                             jank_object_ref a4,
                             jank_object_ref a5,
                             jank_object_ref a6);
  jank_object_ref jank_call7(jank_object_ref f,
                             jank_object_ref a1,
                             jank_object_ref a2,
                             jank_object_ref a3,
                             jank_object_ref a4,
                             jank_object_ref a5,
                             jank_object_ref a6,
                             jank_object_ref a7);
  jank_object_ref jank_call8(jank_object_ref f,
                             jank_object_ref a1,
                             jank_object_ref a2,
                             jank_object_ref a3,
                             jank_object_ref a4,
                             jank_object_ref a5,
                             jank_object_ref a6,
                             jank_object_ref a7,
                             jank_object_ref a8);
  jank_object_ref jank_call9(jank_object_ref f,
                             jank_object_ref a1,
                             jank_object_ref a2,
                             jank_object_ref a3,
                             jank_object_ref a4,
                             jank_object_ref a5,
                             jank_object_ref a6,
                             jank_object_ref a7,
                             jank_object_ref a8,
                             jank_object_ref a9);
  jank_object_ref jank_call10(jank_object_ref f,
                              jank_object_ref a1,
                              jank_object_ref a2,
                              jank_object_ref a3,
                              jank_object_ref a4,
                              jank_object_ref a5,
                              jank_object_ref a6,
                              jank_object_ref a7,
                              jank_object_ref a8,
                              jank_object_ref a9,
                              jank_object_ref a10);
  jank_object_ref jank_call11(jank_object_ref f,
                              jank_object_ref a1,
                              jank_object_ref a2,
                              jank_object_ref a3,
                              jank_object_ref a4,
                              jank_object_ref a5,
                              jank_object_ref a6,
                              jank_object_ref a7,
                              jank_object_ref a8,
                              jank_object_ref a9,
                              jank_object_ref a10,
                              jank_object_ref rest);

  /***** KEYWORDS *****/
  jank_object_ref jank_keyword_intern(jank_object_ref ns, jank_object_ref name);

  /***** CONSTANTS *****/
  jank_object_ref jank_const_nil();
  jank_object_ref jank_const_true();
  jank_object_ref jank_const_false();

  /***** SCALAR OBJECTS *****/
  jank_object_ref jank_integer_create(jank_i64 i);
  jank_object_ref jank_big_integer_create(char const * const s);
  jank_object_ref jank_big_decimal_create(char const * const s);
  jank_object_ref jank_real_create(jank_f64 r);
  jank_object_ref jank_ratio_create(jank_object_ref numerator, jank_object_ref denominator);
  jank_object_ref jank_string_create(char const *s);
  jank_object_ref jank_symbol_create(jank_object_ref ns, jank_object_ref name);
  jank_object_ref jank_character_create(char const *s);
  jank_object_ref jank_regex_create(char const *s);
  jank_object_ref jank_uuid_create(char const *s);
  jank_object_ref jank_inst_create(char const *s);

  /***** COLLECTIONS *****/
  jank_object_ref jank_list_create(jank_u64 size, ...);
  jank_object_ref jank_vector_create(jank_u64 size, ...);
  jank_object_ref jank_map_create(jank_u64 pairs, ...);
  jank_object_ref jank_set_create(jank_u64 size, ...);

  /***** NATIVE INTEROP *****/
  jank_object_ref jank_box(char const *type, void const *o);
  char const *jank_box_type(jank_object_ref o);
  void *jank_unbox(char const *type, jank_object_ref o);
  jank_object_ref jank_tag_pointer(void *ptr);

  /***** FUNCTIONS *****/
  jank_arity_flags jank_function_build_arity_flags(jank_u8 highest_fixed_arity,
                                                   jank_bool is_variadic,
                                                   jank_bool is_variadic_ambiguous);
  jank_object_ref jank_function_create(jank_arity_flags arity_flags);
  void jank_function_set_arity0(jank_object_ref fn, jank_object_ref (*f)(jank_object_ref));
  void jank_function_set_arity1(jank_object_ref fn,
                                jank_object_ref (*f)(jank_object_ref, jank_object_ref));
  void
  jank_function_set_arity2(jank_object_ref fn,
                           jank_object_ref (*f)(jank_object_ref, jank_object_ref, jank_object_ref));
  void jank_function_set_arity3(
    jank_object_ref fn,
    jank_object_ref (*f)(jank_object_ref, jank_object_ref, jank_object_ref, jank_object_ref));
  void jank_function_set_arity4(jank_object_ref fn,
                                jank_object_ref (*f)(jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref));
  void jank_function_set_arity5(jank_object_ref fn,
                                jank_object_ref (*f)(jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref));
  void jank_function_set_arity6(jank_object_ref fn,
                                jank_object_ref (*f)(jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref));
  void jank_function_set_arity7(jank_object_ref fn,
                                jank_object_ref (*f)(jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref));
  void jank_function_set_arity8(jank_object_ref fn,
                                jank_object_ref (*f)(jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref));
  void jank_function_set_arity9(jank_object_ref fn,
                                jank_object_ref (*f)(jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref));
  void jank_function_set_arity10(jank_object_ref fn,
                                 jank_object_ref (*f)(jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref,
                                                      jank_object_ref));

  /***** CLOSURES *****/
  jank_object_ref jank_closure_create(jank_arity_flags arity_flags, void *context);
  void jank_closure_set_arity0(jank_object_ref fn, jank_object_ref (*f)(jank_object_ref));
  void jank_closure_set_arity1(jank_object_ref fn,
                               jank_object_ref (*f)(jank_object_ref, jank_object_ref));
  void
  jank_closure_set_arity2(jank_object_ref fn,
                          jank_object_ref (*f)(jank_object_ref, jank_object_ref, jank_object_ref));
  void jank_closure_set_arity3(
    jank_object_ref fn,
    jank_object_ref (*f)(jank_object_ref, jank_object_ref, jank_object_ref, jank_object_ref));
  void jank_closure_set_arity4(jank_object_ref fn,
                               jank_object_ref (*f)(jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref));
  void jank_closure_set_arity5(jank_object_ref fn,
                               jank_object_ref (*f)(jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref));
  void jank_closure_set_arity6(jank_object_ref fn,
                               jank_object_ref (*f)(jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref));
  void jank_closure_set_arity7(jank_object_ref fn,
                               jank_object_ref (*f)(jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref));
  void jank_closure_set_arity8(jank_object_ref fn,
                               jank_object_ref (*f)(jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref));
  void jank_closure_set_arity9(jank_object_ref fn,
                               jank_object_ref (*f)(jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref,
                                                    jank_object_ref));
  void jank_closure_set_arity10(jank_object_ref fn,
                                jank_object_ref (*f)(jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref,
                                                     jank_object_ref));

  /***** OBJECT PREDICATES *****/
  jank_bool jank_truthy(jank_object_ref o);
  jank_bool jank_equal(jank_object_ref l, jank_object_ref r);

  /***** CONVERSIONS *****/
  jank_uhash jank_to_hash(jank_object_ref o);
  char const *jank_to_string(jank_object_ref o);
  char const *jank_to_code_string(jank_object_ref o);
  jank_i64 jank_to_integer(jank_object_ref o);
  jank_f64 jank_to_real(jank_object_ref o);

  /***** SEQUENCES *****/
  jank_object_ref jank_first(jank_object_ref o);
  jank_object_ref jank_second(jank_object_ref o);

  /***** METADATA *****/
  /* TODO: jank_meta_get, jank_meta_set, jank_with_meta */
  void jank_set_meta(jank_object_ref o, jank_object_ref meta);

  /***** DEREFERENCE *****/
  jank_object_ref jank_deref(jank_object_ref o);

  /***** THROWING *****/
  void jank_throw(jank_object_ref o);

  /***** PROFILING *****/
  void jank_profile_enter(char const *label);
  void jank_profile_exit(char const *label);
  void jank_profile_report(char const *label);

#ifdef __cplusplus
}
#endif
