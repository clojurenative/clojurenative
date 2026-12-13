#pragma once

#include <filesystem>
#include <vector>

#include <jtl/immutable_string.hpp>
#include <jtl/option.hpp>

namespace jank::aot
{
  /* Registers an embedded (bundled) resource: a name mapped to a view of
   * bytes owned elsewhere (typically a static array in the executable).
   * The name is normalized before registration (see normalize_resource_name). */
  void register_resource(jtl::immutable_string const &name, jtl::immutable_string_view const &data);

  /* Looks up an embedded resource by (normalized) name. This does not search
   * the filesystem; use read_resource for that. */
  jtl::option<jtl::immutable_string_view> find_resource(jtl::immutable_string const &name);

  /* Normalizes a resource name into the canonical form used as a map key:
   * backslashes become slashes, leading slashes are stripped, and `.`/`..`
   * segments are resolved lexically. Returns none for empty names and for
   * names that would escape the resource roots (leading `..`). */
  jtl::option<jtl::immutable_string>
  normalize_resource_name(jtl::immutable_string_view const &name);

  /* The ordered resource paths searched by read_resource before falling back
   * to embedded resources. These mirror the module path: the first match
   * wins. JAR entries are not searched here; directories and plain files are. */
  void set_resource_paths(std::vector<jtl::immutable_string> const &paths);
  void set_resource_paths_from_string(jtl::immutable_string_view const &paths,
                                      char const separator);
  std::vector<jtl::immutable_string> resource_paths();

  /* Searches the registered resource paths on the filesystem for `name`.
   * Returns the filesystem path of the first regular file found, if any. */
  jtl::option<std::filesystem::path> find_resource_path(jtl::immutable_string const &name);

  /* Reads a resource by name: searches the registered resource paths on the
   * filesystem first, then falls back to resources embedded in the
   * executable. Returns an owned copy of the contents, or none. */
  jtl::option<jtl::immutable_string> read_resource(jtl::immutable_string const &name);

  bool resource_exists(jtl::immutable_string const &name);

  struct bundled_resource
  {
    jtl::immutable_string name;
    std::filesystem::path path;
  };

  /* Enumerates every file under the given resource paths (recursively) for
   * bundling into an AOT executable. Directory entries are keyed by their
   * path relative to the resource root; plain-file entries by their file
   * name. The first path wins on duplicate names. JAR entries are skipped:
   * a single JAR entry cannot be embedded with `#embed` the way a file can.
   * The result is sorted by name for deterministic code generation. */
  std::vector<bundled_resource> collect_bundled_resources(
    std::vector<jtl::immutable_string> const &paths);
}
