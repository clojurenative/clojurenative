(ns leiningen.cljn.test-build
  (:require [clojure.test :refer [deftest is]]
            [leiningen.core.project :as proj]
            [leiningen.cljn.resolve :as resolve]
            [cljn-build.core :as build]))

(def test-project (proj/read "test-project/project.clj"))

(deftest build-directives
  (is (empty? (build/process-build-directive "/out" "")))
  (is (empty? (build/process-build-directive "/out" "not a build directive")))
  (is (empty? (build/process-build-directive "/out" "cljn-build::an-invalid-directive=123")))
  (is (= (build/process-build-directive "/out" "cljn-build::define=A=B") {:defines {"A" "B"}}))
  (is (= (build/process-build-directive "/out" "cljn-build::include-dir=/absolute/path") {:include-dirs ["/absolute/path"]}))
  (is (= (build/process-build-directive "/out" "cljn-build::include-dir=relative/path") {:include-dirs ["/out/relative/path"]}))
  (is (= (build/process-build-directive "/out" "cljn-build::link-dir=/abslib") {:library-dirs ["/abslib"]}))
  (is (= (build/process-build-directive "/out" "cljn-build::link-dir=rellib") {:library-dirs ["/out/rellib"]}))
  (is (= (build/process-build-directive "/out" "cljn-build::link-library=a-lib") {:linked-libraries ["a-lib"]})))

(deftest build-scoped
  (is (false? (resolve/build-scoped? '[org.cljn/some-dependency "1.0.0"])))
  (is (false? (resolve/build-scoped? '[org.cljn/some-dependency "1.0.0" :exclusions [foo] :classifier "asdf"])))
  (is (true? (resolve/build-scoped? '[org.cljn/some-dependency "1.0.0" :scope "cljn-build"]))))
