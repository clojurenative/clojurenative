#include <algorithm>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

#include <jank/aot/resource.hpp>

namespace jank::aot
{
  namespace
  {
    std::mutex resources_mutex;
    std::unordered_map<jtl::immutable_string, jtl::immutable_string_view> embedded_resources;
    std::vector<jtl::immutable_string> paths;

    jtl::option<std::filesystem::path>
    find_in_paths(jtl::immutable_string const &normalized,
                  std::vector<jtl::immutable_string> const &search_paths)
    {
      for(auto const &root : search_paths)
      {
        if(root.empty())
        {
          continue;
        }

        std::filesystem::path const root_path{ root.c_str() };
        std::error_code ec{};
        if(std::filesystem::is_directory(root_path, ec))
        {
          auto const candidate{ root_path / std::filesystem::path{ normalized.c_str() } };
          if(std::filesystem::is_regular_file(candidate, ec))
          {
            return candidate;
          }
        }
        else if(std::filesystem::is_regular_file(root_path, ec)
                && root_path.filename().generic_string() == normalized)
        {
          /* A plain file on the path is itself a resource under its file name. */
          return root_path;
        }
      }
      return none;
    }
  }

  jtl::option<jtl::immutable_string>
  normalize_resource_name(jtl::immutable_string_view const &name)
  {
    std::string s{ name.data(), name.size() };
    std::replace(s.begin(), s.end(), '\\', '/');
    while(!s.empty() && s.front() == '/')
    {
      s.erase(s.begin());
    }

    auto const normalized{
      std::filesystem::path{ s }.lexically_normal().generic_string()
    };
    if(normalized.empty() || normalized == "." || normalized == ".."
       || normalized.starts_with("../") || normalized.starts_with('/')
       || std::filesystem::path{ normalized }.is_absolute()
       || (normalized.size() >= 2 && normalized[1] == ':'))
    {
      return none;
    }

    return jtl::immutable_string{ normalized.data(), normalized.size() };
  }

  void register_resource(jtl::immutable_string const &name, jtl::immutable_string_view const &data)
  {
    auto const normalized{ normalize_resource_name(name) };
    if(normalized.is_none())
    {
      return;
    }

    std::lock_guard const locked{ resources_mutex };
    embedded_resources.insert_or_assign(normalized.unwrap(), data);
  }

  jtl::option<jtl::immutable_string_view> find_resource(jtl::immutable_string const &name)
  {
    auto const normalized{ normalize_resource_name(name) };
    if(normalized.is_none())
    {
      return none;
    }

    std::lock_guard const locked{ resources_mutex };
    auto const found{ embedded_resources.find(normalized.unwrap()) };
    if(found == embedded_resources.end())
    {
      return none;
    }
    return found->second;
  }

  void set_resource_paths(std::vector<jtl::immutable_string> const &new_paths)
  {
    std::lock_guard const locked{ resources_mutex };
    paths = new_paths;
  }

  void set_resource_paths_from_string(jtl::immutable_string_view const &joined,
                                      char const separator)
  {
    std::vector<jtl::immutable_string> parsed;
    auto const text{ std::string_view{ joined.data(), joined.size() } };
    usize start{};
    while(start < text.size())
    {
      auto const end{ text.find(separator, start) };
      auto const part{ text.substr(start, end == std::string_view::npos ? text.size() - start
                                                                        : end - start) };
      if(!part.empty())
      {
        parsed.emplace_back(part.data(), part.size());
      }
      if(end == std::string_view::npos)
      {
        break;
      }
      start = end + 1;
    }

    set_resource_paths(parsed);
  }

  std::vector<jtl::immutable_string> resource_paths()
  {
    std::lock_guard const locked{ resources_mutex };
    return paths;
  }

  jtl::option<std::filesystem::path> find_resource_path(jtl::immutable_string const &name)
  {
    auto const normalized{ normalize_resource_name(name) };
    if(normalized.is_none())
    {
      return none;
    }
    return find_in_paths(normalized.unwrap(), resource_paths());
  }

  jtl::option<jtl::immutable_string> read_resource(jtl::immutable_string const &name)
  {
    auto const normalized{ normalize_resource_name(name) };
    if(normalized.is_none())
    {
      return none;
    }
    auto const &key{ normalized.unwrap() };

    /* Filesystem first, so a resource path can override a bundled resource
     * during development, mirroring classpath ordering on the JVM. */
    if(auto const fs_path{ find_in_paths(key, resource_paths()) }; fs_path.is_some())
    {
      std::ifstream in{ fs_path.unwrap(), std::ios::binary };
      if(in)
      {
        auto const contents{ std::string{ std::istreambuf_iterator<char>{ in },
                                          std::istreambuf_iterator<char>{} } };
        return jtl::immutable_string{ contents.data(), contents.size() };
      }
    }

    if(auto const embedded{ find_resource(key) }; embedded.is_some())
    {
      auto const view{ embedded.unwrap() };
      return jtl::immutable_string{ view.data(), view.size() };
    }

    return none;
  }

  bool resource_exists(jtl::immutable_string const &name)
  {
    return read_resource(name).is_some();
  }

  std::vector<bundled_resource> collect_bundled_resources(
    std::vector<jtl::immutable_string> const &search_paths)
  {
    std::vector<bundled_resource> collected;
    std::unordered_set<jtl::immutable_string> seen;

    auto const add{ [&](jtl::immutable_string const &name, std::filesystem::path const &path) {
      if(auto const normalized{ normalize_resource_name(name) }; normalized.is_some()
         && seen.insert(normalized.unwrap()).second)
      {
        collected.push_back({ normalized.unwrap(), path });
      }
    } };

    for(auto const &root : search_paths)
    {
      if(root.empty())
      {
        continue;
      }

      std::filesystem::path const root_path{ root.c_str() };
      std::error_code ec{};
      if(std::filesystem::is_directory(root_path, ec))
      {
        for(auto const &entry : std::filesystem::recursive_directory_iterator{ root_path, ec })
        {
          if(entry.is_regular_file(ec))
          {
            auto const relative{ entry.path().lexically_relative(root_path) };
            add(relative.generic_string().c_str(), entry.path());
          }
        }
      }
      else if(std::filesystem::is_regular_file(root_path, ec)
              && root_path.extension().string() != ".jar")
      {
        add(root_path.filename().generic_string().c_str(), root_path);
      }
      /* JARs are skipped; see the header comment. */
    }

    std::sort(collected.begin(), collected.end(), [](bundled_resource const &l,
                                                      bundled_resource const &r) {
      return l.name < r.name;
    });
    return collected;
  }
}
