catch2_dep = dependency('catch2-with-main')

unit_tests = executable(
  'colex_tests',
  files('smoke_test.cpp'),
  include_directories : colex_include,
  dependencies : [colex_dep, catch2_dep],
)

test('unit', unit_tests, timeout : 60)
