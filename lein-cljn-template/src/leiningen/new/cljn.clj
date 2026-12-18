(ns leiningen.new.cljn
  (:require [leiningen.new.templates :refer [renderer project-name
                                             ->files sanitize-ns name-to-path
                                             multi-segment]]
            [leiningen.core.main :as main]))

(defn cljn [name]
  (let [render (renderer "cljn")
        main-ns (multi-segment (sanitize-ns name) "main")
        data {:raw-name name
              :name (project-name name)
              :namespace main-ns
              :nested-dirs (name-to-path main-ns)}]
    (main/info "Generating a project called" name "based on the 'cljn' template.")
    (->files data
             ["project.clj" (render "project.clj" data)]
             ["src/{{nested-dirs}}.cljn" (render "main.cljn" data)]
             ["test/{{nested-dirs}}_test.cljn" (render "test.cljn" data)]
             ["LICENSE" (render "LICENSE" data)])))
