(require '[test-build-dependency.core :as tbd])

(println "cljn-build::define=I_LIKE=TURTLES")
(println "cljn-build::include-dir=foobar")
(println "cljn-build::link-dir=somepath")
(println "cljn-build::link-library=foolib")
(println "cljn-build::link-library=barlib")
(println "Hello cljn build!")
(tbd/hello)
