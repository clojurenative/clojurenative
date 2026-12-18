(ns leiningen.cljn.test-bb
  (:require [clojure.test :refer [deftest]]
            [babashka.process :as proc]))

;; Verify that cljn-build loads without errors in Babashka.
(deftest load-cljn-build-in-bb
  (->
   (proc/sh "bb -cp src/ -e \"(require 'cljn-build.core)\"")
   (proc/check)))
