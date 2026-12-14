catch2_dep = dependency('catch2-with-main')

unit_tests = executable(
  'colex_tests',
  files(
    'image_test.cpp',
    'types_test.cpp',
    'detector_test.cpp',
    'background_test.cpp',
    'extractor_test.cpp',
    'sequence_test.cpp',
    'order_test.cpp',
    'source_test.cpp',
    'sources_test.cpp',
  ),
  include_directories : colex_include,
  dependencies : [colex_dep, catch2_dep],
)

test('unit', unit_tests, timeout : 60)
