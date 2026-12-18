(defproject org.clojurenative/lein-cljn "2026.12-1"
  :description "Build your ClojureNative projects using Leiningen."
  :url "https://jank-lang.org/"
  :license {:name "MPL 2.0"
            :url "https://www.mozilla.org/en-US/MPL/2.0/"}
  :dependencies [[org.clojure/clojure "1.12.8"]
                 [babashka/fs "0.5.35"]
                 [babashka/process "0.6.27"]
                 [leiningen-core "2.13.1"]
                 [org.clojure/tools.cli "1.4.256"]
                 [org.clojure/tools.namespace "1.5.1"]]
  :profiles {:dev {:dependencies [[nubank/matcher-combinators "3.11.1"]]}}
  :eval-in-leiningen true)
