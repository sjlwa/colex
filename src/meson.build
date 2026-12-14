colex_core_sources = files(
  'utils/logging.cpp',
  'utils/image.cpp',
  'core/grid_utils.cpp',
  'core/detector.cpp',
  'core/line_detector.cpp',
  'core/projection_detector.cpp',
  'core/background.cpp',
  'core/extractor.cpp',
  'core/sequence.cpp',
  'core/order.cpp',
  'core/source.cpp',
)

colex_core_deps = [
  opencv_dep,
  fmt_dep,
  spdlog_dep,
  nlohmann_json_dep,
]

colex_core_lib = static_library(
  'colex_core',
  colex_core_sources,
  include_directories : colex_include,
  dependencies : colex_core_deps,
)

colex_dep = declare_dependency(
  link_with : colex_core_lib,
  include_directories : colex_include,
  dependencies : colex_core_deps,
  compile_args : ['-DCOLEX_VERSION="' + meson.project_version() + '"'],
)

executable(
  'colex',
  files(
    'main.cpp',
    'cli/arguments.cpp',
    'cli/commands.cpp',
  ),
  dependencies : [colex_dep, cli11_dep],
  install : true,
)
