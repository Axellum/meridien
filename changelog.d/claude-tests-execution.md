### Changed

- `lancer.py --execution` runs the core tests without asking the compiler to
  evaluate them first. The clang job of the CI and the commit hook use it: the
  whole suite takes about two minutes on the author's PC instead of more than
  fifteen. The g++ job still evaluates every test at compile time
  ([tools](../docs/outils.md)).
