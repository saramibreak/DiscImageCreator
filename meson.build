project(
  'DiscImageCreator',
  'c',
  'cpp',
  license : 'Apache-2.0',
  default_options : ['buildtype=release', 'prefix=/usr', 'cpp_std=c++11']
)

conf_data = configuration_data()

if target_machine.system() in ['linux', 'darwin']
  build_date = run_command('date', '+%Y%m%d').stdout().strip()
  build_time = run_command('date', '+%H%M%S').stdout().strip()
  zlib_dep = dependency('zlib', required: true, method: 'system')
  add_project_arguments('-include', 'winCompat.h', language : 'cpp')
  inc = [include_directories('DiscImageCreator/'), include_directories('DiscImageCreator/_external'), include_directories('DiscImageCreator/_compat')]
endif

deps = [zlib_dep]
crypto_backend = 'DiscImageCreator/_external/ps3auth/crypto_backend_openssl.c'

if host_machine.system() == 'darwin'
  applefw_dep = dependency(
    'appleframeworks',
    modules: ['CoreFoundation', 'IOKit'],
    required: true
  )
  deps += applefw_dep

  cpp = meson.get_compiler('cpp')
  deps += cpp.find_library('iconv', required: true)

  crypto_backend = 'DiscImageCreator/_external/ps3auth/crypto_backend_commoncrypto.c'
else
  deps += dependency('openssl', required: true, method: 'system')
endif

conf_data.set('build_date', build_date)
conf_data.set('build_time', build_time)

builddatetime_h = configure_file(
  input: 'DiscImageCreator/buildDateTime.h.in',
  output: 'buildDateTime.h',
  configuration: conf_data,
)

libarchive_lib = static_library(
  'archive_cab',
  sources: [
    'DiscImageCreator/_external/libarchive/archive_acl.c',
    'DiscImageCreator/_external/libarchive/archive_check_magic.c',
    'DiscImageCreator/_external/libarchive/archive_entry.c',
    'DiscImageCreator/_external/libarchive/archive_entry_sparse.c',
    'DiscImageCreator/_external/libarchive/archive_entry_xattr.c',
    'DiscImageCreator/_external/libarchive/archive_read.c',
    'DiscImageCreator/_external/libarchive/archive_read_open_filename.c',
    'DiscImageCreator/_external/libarchive/archive_read_support_filter_none.c',
    'DiscImageCreator/_external/libarchive/archive_read_support_format_cab.c',
    'DiscImageCreator/_external/libarchive/archive_string.c',
    'DiscImageCreator/_external/libarchive/archive_string_sprintf.c',
    'DiscImageCreator/_external/libarchive/archive_util.c',
    'DiscImageCreator/_external/libarchive/archive_virtual.c',
  ],
  include_directories: inc,
  dependencies: zlib_dep.partial_dependency(compile_args: true, includes: true),
  c_args: ['-DHAVE_CONFIG_H'],
)

executable(
  meson.project_name(),
  sources: [
    builddatetime_h,
    'DiscImageCreator/DiscImageCreator.cpp',
    'DiscImageCreator/_external/abgx360.c',
    'DiscImageCreator/_external/aes.c',
    'DiscImageCreator/_external/aesni.c',
    'DiscImageCreator/_external/crc16ccitt.c',
    'DiscImageCreator/_external/crc32.c',
    'DiscImageCreator/_external/ECCEDC.cpp',
    'DiscImageCreator/_external/md5c.c',
    'DiscImageCreator/_external/NonStandardFunction.cpp',
    'DiscImageCreator/_external/platform_util.c',
    'DiscImageCreator/_external/prngcd.cpp',
    'DiscImageCreator/_external/reedSolomonGF64.cpp',
    'DiscImageCreator/_external/rijndael-alg-fst.c',
    'DiscImageCreator/_external/sha1.c',
    'DiscImageCreator/_external/sha224-256.c',
    'DiscImageCreator/_external/sha384-512.c',
    'DiscImageCreator/_external/tinyxml2.cpp',
    'DiscImageCreator/_external/xxhash.c',
    'DiscImageCreator/_external/libunshield/component.c',
    'DiscImageCreator/_external/libunshield/converter.c',
    'DiscImageCreator/_external/libunshield/directory.c',
    'DiscImageCreator/_external/libunshield/file.c',
    'DiscImageCreator/_external/libunshield/file_group.c',
    'DiscImageCreator/_external/libunshield/helper.c',
    'DiscImageCreator/_external/libunshield/libunshield.c',
    'DiscImageCreator/_external/libunshield/log.c',
    'DiscImageCreator/_external/libunshield/setup.c',
    'DiscImageCreator/_external/ps3auth/auth_service.c',
    crypto_backend,
    'DiscImageCreator/_external/ps3auth/data_unwrap.c',
    'DiscImageCreator/_external/ps3auth/drive_proto.c',
    'DiscImageCreator/_external/ps3auth/drive_transport_execscsi.cpp',
    'DiscImageCreator/_external/ps3auth/odd_ctx.c',
    'DiscImageCreator/_external/ps3auth/odd_tables.c',
    'DiscImageCreator/_external/ps3auth/session_keys.c',
    'DiscImageCreator/_compat/winCompat.cpp',
    'DiscImageCreator/calcHash.cpp',
    'DiscImageCreator/check.cpp',
    'DiscImageCreator/convert.cpp',
    'DiscImageCreator/execIoctl.cpp',
    'DiscImageCreator/execScsiCmd.cpp',
    'DiscImageCreator/execScsiCmdforCD.cpp',
    'DiscImageCreator/execScsiCmdforCDCheck.cpp',
    'DiscImageCreator/execScsiCmdforDVD.cpp',
    'DiscImageCreator/execScsiCmdforFileSystem.cpp',
    'DiscImageCreator/execTapeCmd.cpp',
    'DiscImageCreator/fix.cpp',
    'DiscImageCreator/get.cpp',
    'DiscImageCreator/init.cpp',
    'DiscImageCreator/output.cpp',
    'DiscImageCreator/outputFileSystem.cpp',
    'DiscImageCreator/outputIoctlLog.cpp',
    'DiscImageCreator/outputScsiCmdLog.cpp',
    'DiscImageCreator/outputScsiCmdLogforCD.cpp',
    'DiscImageCreator/outputScsiCmdLogforDVD.cpp',
    'DiscImageCreator/set.cpp',
    'DiscImageCreator/xml.cpp',
  ],
  include_directories: inc,
  dependencies: deps,
  link_with: libarchive_lib,
  cpp_args: [ '-Wall', '-Wextra', '-Wno-unknown-pragmas'],
  c_args: [ '-Wall', '-Wextra', '-Wno-unknown-pragmas'],
  install: true,
  install_dir: get_option('bindir'),
)

# copy assets into build directory for easier testing
fs = import('fs')

if meson.version().version_compare('>=0.64.0')
  fs.copyfile('Release_ANSI/driveOffset.txt')
  fs.copyfile('Release_ANSI/default.dat')
  fs.copyfile('Release_ANSI/C2ErrorProtect.txt')
  fs.copyfile('Release_ANSI/ReadErrorProtect.txt')
else
  configure_file(
    input: 'Release_ANSI/driveOffset.txt',
    output: 'driveOffset.txt',
    copy: true,
  )
  configure_file(
    input: 'Release_ANSI/default.dat',
    output: 'default.dat',
    copy: true,
  )
  configure_file(
    input: 'Release_ANSI/C2ErrorProtect.txt',
    output: 'C2ErrorProtect.txt',
    copy: true,
  )
  configure_file(
    input: 'Release_ANSI/ReadErrorProtect.txt',
    output: 'ReadErrorProtect.txt',
    copy: true,
  )
endif

install_data(
  sources: [
    'Release_ANSI/default.dat',
    'Release_ANSI/driveOffset.txt',
    'Release_ANSI/C2ErrorProtect.txt',
    'Release_ANSI/ReadErrorProtect.txt',
  ],
  install_dir: get_option('datadir') / meson.project_name(),
)
