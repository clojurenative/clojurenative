(defproject {{raw-name}} "0.1-SNAPSHOT"
  :license {:name "MPL 2.0"
            :url "https://www.mozilla.org/en-US/MPL/2.0/"}
  :dependencies []
  :plugins [[org.clojurenative/lein-cljn "2026.12-1"]]
  :middleware [leiningen.cljn/middleware]
  :main {{namespace}}
  :profiles {:base {:cljn {:target-dir "target/debug"
                           :optimization-level 0}}
             :release {:cljn {:target-dir "target/release"
                              :optimization-level 3}}})
