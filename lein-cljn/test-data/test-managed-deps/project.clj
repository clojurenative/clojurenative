(defproject org.clojurenative/test-managed-deps "0.1.0"
  :description "FIXME: write description"
  :url "https://example.com/FIXME"
  :license {:name "MPL 2.0"
            :url  "https://www.mozilla.org/en-US/MPL/2.0/"}
  :plugins [[org.clojurenative/lein-cljn "LATEST"]]
  :middleware [leiningen.cljn/middleware]
  :managed-dependencies [[org.clojurenative.commons/fake-imgui-sys "2026.06-1"]]
  :dependencies [[org.clojurenative.commons/fake-imgui-sys nil]
                 [org.clojurenative.commons/fake-imgui-opengl2-sys "2026.06-6"]])
