project('jmgtk', 'cpp',
  version: '3.0.0',
  meson_version: '>= 1.3.0',
  default_options: ['cpp_std=c++17', 'warning_level=2', 'buildtype=debugoptimized'],
)

app_id = 'net.jugglemaster.JuggleMaster'

gtkmm_dep = dependency('gtkmm-4.0', version: '>= 4.12')
adw_dep = dependency('libadwaita-1', version: '>= 1.8')
epoxy_dep = dependency('epoxy')
# gettext: in the C library with glibc; elsewhere libintl, which GLib's flags carry where Meson does not find it
intl_dep = dependency('intl', required: false)

# subprojects/jmlib links to src/jmlib; GTK on macOS only gives a desktop core-profile context
host = host_machine.system()
gl_core = host == 'darwin'

cmake = import('cmake')
jmlib_opts = cmake.subproject_options()
jmlib_opts.add_cmake_defines({
  'JMLIB_GLES': not gl_core,
  'JMLIB_GL_CORE': gl_core,
  'CMAKE_POSITION_INDEPENDENT_CODE': true,
})
jmlib_opts.set_override_option('warning_level', '0')
jmlib_proj = cmake.subproject('jmlib', options: jmlib_opts)

if gl_core
  gl_dep = dependency('appleframeworks', modules: ['OpenGL'])
else
  gl_dep = dependency('glesv2')
endif

jmlib_dep = declare_dependency(
  dependencies: [jmlib_proj.dependency('jmlib'), jmlib_proj.dependency('jmcore'), gl_dep],
)

fs = import('fs')
i18n = import('i18n')
gettext_package = 'jmgtk'

conf = configuration_data()
conf.set_quoted('GETTEXT_PACKAGE', gettext_package)
conf.set_quoted('JMGTK_LOCALE_DIR', get_option('prefix') / get_option('localedir'))
conf.set_quoted('JMGTK_BUILD_LOCALE_DIR', meson.project_build_root() / 'po')
# A language with a translation, to tell whether the translations are installed
conf.set_quoted('JMGTK_PROBE_LANGUAGE', fs.read('po/LINGUAS').strip().split()[0])
conf.set_quoted('JMGTK_APP_ID', app_id)
conf.set_quoted('JMGTK_VERSION', meson.project_version())
conf.set10('JMGTK_GL_CORE', gl_core)
# The pattern library: installed under the data dir, else read from the source tree
install_subdir('../../data/library', install_dir: get_option('datadir') / 'jmgtk', exclude_files: ['schema.json'])
conf.set_quoted('JMGTK_LIBRARY_DIR', get_option('prefix') / get_option('datadir') / 'jmgtk' / 'library')
conf.set_quoted('JMGTK_SOURCE_LIBRARY_DIR', meson.project_source_root() / '..' / '..' / 'data' / 'library')
configure_file(output: 'config.h', configuration: conf)

subdir('po')

datadir = get_option('datadir')
desktop_file = i18n.merge_file(
  input: 'data' / app_id + '.desktop.in',
  output: app_id + '.desktop',
  type: 'desktop',
  po_dir: 'po',
  install: true,
  install_dir: datadir / 'applications',
)
metainfo_file = i18n.merge_file(
  input: 'data' / app_id + '.metainfo.xml.in',
  output: app_id + '.metainfo.xml',
  po_dir: 'po',
  install: true,
  install_dir: datadir / 'metainfo',
)
install_data('data/icons/hicolor/scalable/apps' / app_id + '.svg',
  install_dir: datadir / 'icons/hicolor/scalable/apps')
install_data('data/icons/hicolor/symbolic/apps' / app_id + '-symbolic.svg',
  install_dir: datadir / 'icons/hicolor/symbolic/apps')
# jmlib's BSD licence asks for its notice with every binary
install_data('../../COPYING', '../../COPYING.jmlib', '../../LICENSE', install_dir: datadir / 'licenses' / app_id)
install_data('third_party/qrcodegen/LICENSE', rename: 'LICENSE.qrcodegen', install_dir: datadir / 'licenses' / app_id)

desktop_file_validate = find_program('desktop-file-validate', required: false)
if desktop_file_validate.found()
  test('desktop file', desktop_file_validate, args: [desktop_file])
endif
appstreamcli = find_program('appstreamcli', required: false)
if appstreamcli.found()
  test('metainfo', appstreamcli, args: ['validate', '--no-net', '--explain', metainfo_file])
endif

gnome = import('gnome')
resources = gnome.compile_resources('jmgtk-resources', 'data/jmgtk.gresource.xml',
  source_dir: ['data', '../../data'])

executable('jmgtk',
  'src/main.cpp',
  'src/about.cpp',
  'src/application.cpp',
  'src/commands.cpp',
  'src/diagram_strip.cpp',
  'src/generator_section.cpp',
  'src/info.cpp',
  'src/library.cpp',
  'src/links.cpp',
  'src/menu.cpp',
  'src/model.cpp',
  'src/object_picker.cpp',
  'src/quick_bar.cpp',
  'src/window.cpp',
  'src/juggler_view.cpp',
  'src/screenshot.cpp',
  'src/sheet.cpp',
  'src/signals.cpp',
  'src/store.cpp',
  'third_party/qrcodegen/qrcodegen.cpp',
  resources,
  include_directories: include_directories('third_party/qrcodegen'),
  dependencies: [gtkmm_dep, adw_dep, epoxy_dep, intl_dep, jmlib_dep],
  install: true,
)

# The icon and desktop caches are refreshed only where their tools are installed
gnome.post_install(
  gtk_update_icon_cache: find_program('gtk4-update-icon-cache', 'gtk-update-icon-cache', required: false).found(),
  update_desktop_database: find_program('update-desktop-database', required: false).found(),
)
