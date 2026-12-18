(defproject org.clojurenative/test-child "0.1.0"
  :description "FIXME: write description"
  :url "https://example.com/FIXME"
  :license {:name "MPL 2.0"
            :url  "https://www.mozilla.org/en-US/MPL/2.0/"}
  :plugins [[org.clojurenative/lein-cljn "LATEST"]]
  :middleware [leiningen.cljn/middleware]
  :dependencies [[org.clojurenative/test-grandchild "0.1.0"]
                 [org.clojurenative/test-grandchild2 "0.1.0"]])
