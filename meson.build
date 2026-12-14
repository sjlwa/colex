project(
  'colex',
  'cpp',
  version : '0.1.0',
  meson_version : '>= 1.3.0',
  default_options : [
    'warning_level=3',
    'cpp_std=c++20',
  ],
)

opencv_dep = dependency('opencv5')
fmt_dep = dependency('fmt')
spdlog_dep = dependency('spdlog')
nlohmann_json_dep = dependency('nlohmann_json')
cli11_dep = dependency('CLI11')

colex_include = include_directories('include')

subdir('src')

if get_option('tests')
  subdir('tests')
endif
