#!/usr/bin/env bb

(ns cljn.lein-cljn.core
  (:require [cljn.util :as util]
            [cljn.lein-cljn.test]))

(defn -main [{:keys [validate-formatting? build?]}]
  (util/log-boundary "lein-cljn")

  ; Formatting
  ; TODO:Common fn for this.

  ; Codecov (merge results)
  (cljn.lein-cljn.test/-main {:enabled? build?}))

(when (= *file* (System/getProperty "babashka.file"))
  (-main {:validate-formatting? true
          :build? true}))
