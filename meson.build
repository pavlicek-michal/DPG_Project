project('nanogolem', ['c', 'cpp'],
	version: '0.96',
	# probably could be even a bit lower than 0.60.0, but we need at least 0.54.0,
	# which is where the `meson compile` subcommand was added
	meson_version: '>=0.60.0',
	default_options : [
		'c_std=c11', 'cpp_std=c++17',
		'default_library=static',
		'b_lto=true', # enable Link-Time Optimization
	])

assert(
	build_machine.system() != 'windows' or (meson.get_compiler('c').get_id() != 'clang'
		and meson.get_compiler('cpp').get_id() != 'clang'),
	'Building using `clang` on Windows is currently (Meson v0.63.0) not supported, because of resource ' +
	'compiler issues (see https://github.com/mesonbuild/meson/issues/4105). Use MSVC instead.')


# setup the `assimp` dependency
assimp_dep = dependency('assimp', required: false)
if not assimp_dep.found()
	# did not find system-wide installation of assimp
	cmake = import('cmake')
	assimp_opts = cmake.subproject_options()
	assimp_opts.set_install(false)
	assimp_opts.add_cmake_defines({
		'BUILD_SHARED_LIBS': false, # we want a static library
		'ASSIMP_BUILD_ZLIB': true,
		# build type is unfortunately not propagated automatically to CMake subprojects
		'CMAKE_BUILD_TYPE': get_option('debug') ? 'Debug' : 'Release',
	})
	assimp_dep = cmake.subproject('assimp', options: assimp_opts).dependency('assimp')
endif

# setup the `glm` dependency
glm_dep = dependency('glm', required: true)

executable('nanogolem',
	# these two constants are used in nanogolem, defined in the .vcxproj file
	# originally, backslash (0x5c) was used for Windows, but they now understand /
	# (forward slash) well enough, so we just use / on all platforms
	cpp_args: ['-DM_1_LN2=1.44269502163f', '-DDIRCAT=0x2f','-D_CRT_SECURE_NO_WARNINGS','-D__UNIX__'],
	dependencies: [
		assimp_dep,
		glm_dep,
		dependency('libpng'),
	],
	sources: [
		'src/appcore.cpp',
		'src/asds.cpp',
		'src/assimpparse.cpp',
		'src/basrnd.cpp',
		'src/basstr.cpp',
		'src/brdfmodel.cpp',
		'src/color.cpp',
		'src/coords3d.cpp',
		'src/dotcount.cpp',
		'src/environ.cpp',
		'src/errorg.cpp',
		'src/hdrimg.cpp',
		'src/hdrio.cpp',
		'src/hminfo.cpp',
		'src/insertionbvh.cpp',
		'src/main.cpp',
		'src/ray.cpp',
		'src/rt00app.cpp',
		'src/rtcore.cpp',
		'src/rtcoreca.cpp',
		'src/sbbox.cpp',
		'src/scene.cpp',
		'src/talloc.cpp',
		'src/tdbvh.cpp',
		'src/timer.cpp',
		'src/triangle.cpp',
		'src/viewpars.cpp',
		'src/world.cpp'
	])
