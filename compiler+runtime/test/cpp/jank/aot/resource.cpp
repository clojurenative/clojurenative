#include <filesystem>
#include <fstream>

#include <jank/aot/resource.hpp>

/* This must go last; doctest and glog both define CHECK and family. */
#include <doctest/doctest.h>

namespace jank::aot
{
  namespace
  {
    struct resource_root_fixture
    {
      std::filesystem::path root;

      resource_root_fixture()
        : root{ std::filesystem::temp_directory_path() / "jank-aot-resource-test" }
      {
        std::error_code ec{};
        std::filesystem::remove_all(root, ec);
        std::filesystem::create_directories(root / "config");
        {
          std::ofstream out{ root / "hello.txt" };
          out << "hello from the filesystem\n";
        }
        {
          std::ofstream out{ root / "config" / "app.edn" };
          out << "{:key true}\n";
        }
        set_resource_paths({ root.generic_string().c_str() });
      }

      ~resource_root_fixture()
      {
        std::error_code ec{};
        std::filesystem::remove_all(root, ec);
        /* Resource state is global; leave it clean for other test cases. */
        set_resource_paths({});
      }
    };
  }

  TEST_SUITE("aot::resource")
  {
    TEST_CASE("normalize_resource_name")
    {
      SUBCASE("plain")
      {
        CHECK_EQ("hello.txt", normalize_resource_name("hello.txt").unwrap());
      }
      SUBCASE("leading slash is stripped")
      {
        CHECK_EQ("config/app.edn", normalize_resource_name("/config/app.edn").unwrap());
      }
      SUBCASE("backslashes become slashes")
      {
        CHECK_EQ("config/app.edn", normalize_resource_name(R"(config\app.edn)").unwrap());
      }
      SUBCASE("dot segments are resolved")
      {
        CHECK_EQ("config/app.edn", normalize_resource_name("config/./app.edn").unwrap());
      }
      SUBCASE("escaping the root is rejected")
      {
        CHECK(normalize_resource_name("../secret.txt").is_none());
        CHECK(normalize_resource_name("config/../../secret.txt").is_none());
      }
      SUBCASE("empty is rejected")
      {
        CHECK(normalize_resource_name("").is_none());
      }
    }

    TEST_CASE("read_resource searches the filesystem first")
    {
      resource_root_fixture const fixture;

      static char const embedded_hello[]{ "hello from the executable" };
      register_resource("hello.txt", { embedded_hello, sizeof(embedded_hello) - 1 });

      SUBCASE("filesystem wins over embedded")
      {
        auto const contents{ read_resource("hello.txt") };
        REQUIRE(contents.is_some());
        CHECK_EQ("hello from the filesystem\n", contents.unwrap());
      }
      SUBCASE("nested paths")
      {
        auto const contents{ read_resource("config/app.edn") };
        REQUIRE(contents.is_some());
        CHECK_EQ("{:key true}\n", contents.unwrap());
      }
      SUBCASE("missing resource")
      {
        CHECK(read_resource("missing.txt").is_none());
        CHECK(!resource_exists("missing.txt"));
      }
      SUBCASE("traversal does not reach the filesystem")
      {
        CHECK(read_resource("../hello.txt").is_none());
      }
    }

    TEST_CASE("read_resource falls back to embedded resources")
    {
      resource_root_fixture const fixture;

      static char const embedded_only[]{ "only in the executable" };
      register_resource("embedded.txt", { embedded_only, sizeof(embedded_only) - 1 });

      SUBCASE("embedded fallback")
      {
        auto const contents{ read_resource("embedded.txt") };
        REQUIRE(contents.is_some());
        CHECK_EQ("only in the executable", contents.unwrap());
      }
      SUBCASE("leading slash finds the same embedded resource")
      {
        CHECK(find_resource("/embedded.txt").is_some());
      }
    }

    TEST_CASE("collect_bundled_resources")
    {
      resource_root_fixture const fixture;

      /* The same root twice: the first match wins, so no duplicates. */
      auto const bundled{ collect_bundled_resources(
        { fixture.root.generic_string().c_str(), fixture.root.generic_string().c_str() }) };

      REQUIRE_EQ(2, bundled.size());
      CHECK_EQ("config/app.edn", bundled[0].name);
      CHECK_EQ("hello.txt", bundled[1].name);
    }

    TEST_CASE("set_resource_paths_from_string")
    {
      set_resource_paths_from_string(":/one:/two::/three:", ':');

      auto const paths{ resource_paths() };
      REQUIRE_EQ(3, paths.size());
      CHECK_EQ("/one", paths[0]);
      CHECK_EQ("/two", paths[1]);
      CHECK_EQ("/three", paths[2]);

      set_resource_paths({});
    }
  }
}
