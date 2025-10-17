This Meson-based nanogolem distribution for the MESON build system was prepared 
by Matej Kafka, October 19, 2022. It was changed by using GLM in October
2023 by Vlastimil Havran and updated/cleaned up in November 5, 2023, version 0.96.
In 2024 it was checked again for correctness. Update October by adding more
variants to run make via CMAKE or QT qmake utility.

# nanoGOLEM package

https://cw.fel.cvut.cz/wiki/courses/b4m39dpg/parttime/start

NanoGOLEM package itself was written by Vlastimil Havran (Czech Technical
University in Prague, FEE) and other authors. This Meson-based package was
authored by Matej Kafka ([kafkamat AT fel.cvut.cz]).

## Installation & Build

For building nanoGOLEM, [Git](https://git-scm.com/),
[CMake](https://cmake.org/), [Meson](https://mesonbuild.com/) and
[Ninja](https://ninja-build.org/) must be installed. Additionally, Meson
requires Python 3 (typically already installed).

On Windows, install these dependencies using your preferred tooling.  On
Ubuntu & Debian, you can install all of these by running:

```bash
> sudo apt install git cmake ninja-build python3-pip
# install meson using pip, `apt` repositories provide an old version
# at least Meson v0.60.0 is recommended
> sudo pip3 install meson
```

In case of problems during the build check version of Meson (Linux on
commandline: > meson -v ). For older versions of Meson it likely will not
compile.

You may also need to install libraries GLM and ASSIMP, under Linux for example:
> sudo apt-get install libglm-dev libassimp-dev

After the build dependencies are installed, build the project nanoGOLEM in
fast/release compilation version (like -O2 for compiler) by running:

```powershell
# Windows
> .\build-release.cmd

# Linux
> make
```

After the build completes, the resulting `nanogolem` binary is stored at
`build-release/nanogolem(.exe)`.

For a debug build, run `.\build-debug.cmd` on Windows, and `make debug` on
Linux.  The resulting `nanogolem` binary is stored at
`build-debug/nanogolem(.exe)`.

The build is tested to work on Windows 10 (using MSVC, clang is not
supported) and Ubuntu 22.04 and Debian 11 (gcc and clang), but it should
also build on other platforms.

## Usage

Due to the large size of the scene objects, there's only one test scene
bundled in the provided archive.  You should download the remaining scene
files from [https://cw.fel.cvut.cz/wiki/courses/b4m39dpg/parttime/start]()
(section "Testing Scenes in Wavefront OBJ format").

```
> cd data

// Check the text file *.view
// -vp is the 'camera view point' in 3D space, -vd specifies 'view direction' as unit vector,
// -vu is the orientation of the screen by 'view up' vector and -vf defines view angle in radians
// -s scenes/A10.obj specifies geometry file in Wavefront view format
> more scenes/A10.view

// Now try to render the scene specified by the file A10.view
> ../build-release/nanogolem -Eglobal.env scenes/A10.view

// List the HDR image file created by rendering (HDR ... high dynamic range format)
> ls -l scenes/*.hdr

// Use a HDR viewer to see the image on the desktop
// move the blue rectangle to see the image to the left
> pfsv scenes/A10.hdr

// Run rendering for another scenes
> ../build-release/nanogolem -Eglobal.env scenes/Armadillo_B.view

// View the image in the image viewer for this scene,
// move the blue rectangle to see the image to the left
> pfsv scenes/Armadillo_B.hdr

// Modify some parameters on a commandline for the same scenes, e.g. width and height of the
// output image
> ../build-release/nanogolem -Eglobal.env -W200 -H200 scenes/Armadillo_B.view

// The same as above, but using full names for width and height parameters
// redefining default values given in global.env file:
> ./bin/nanogolem -Eglobal.env -DSetCamera.imageWidth=200 -DSetCamera.imageWidth=200 scenes/Armadillo_B.view

// Note that you can also rewrite the required values in the file
// global.env if you do not want to specify those in the commandline.
// Another quick option to save you changing commandline is to use the
// second envifornment file like my.env with some specific
// setting and hence run it as -Emy.env in the commandline.

// Again view the image in the image viewer, move the blue range to the left
> pfsv scenes/Armadillo_B.hdr
```

## Tips

### Image viewers

Note to Linux users: just follow the steps below with the description. 
Please install pfstools and pfsview packages to view the images:

```bash
> sudo apt-get install pfstools pfsview
```

or using also GL version:

```bash
> sudo apt-get install pfstools pfsview pfsglview
```

Note to MS Windows users: it is the same, when you do that from console, it
is different from MSVC environment.  For viewing images, we recommend
PFSTOOLS viewier, partial instalation under MS Windows located at
[https://sourceforge.net/projects/pfstools/files/pfstools_visual_studio_incomplete/](). 
Follow the text on the web!!!

Another excellent HDR image format viewer even better than traditional PFSTools is TEV:
[https://github.com/Tom94/tev](). If you use MS Windows, then TEV is likely
preferred by you.

### HDR image file format

The short descriptin of HDR (high dynamic range) image file format by Greg
Ward description is located at:
[https://en.wikipedia.org/wiki/RGBE_image_format]().  You can also check the
original paper at, PDF page 109-112, book page 80-83, only 4 pages long:
[https://cw.fel.cvut.cz/wiki/_media/courses/b4m39dpg/parttime/graphicsgems2.pdf]()

Short info: the basic property of HDR image file format is that the depth of
each pixel is much higher than 8 bits for each R,G,B color channel.  Please
read the wiki page or the paper.

Also check the webpage with HDR viewer of the image, move the blue rectangle
to the left and right and change the width of the blue rectangle:
http://pfstools.sourceforge.net/hdrhtml.html

## Matej Kafka note: Why is Meson used instead of CMake?

CMake causes pain.  I don't like pain.  I first spent about 8 hours trying
to build nanoGOLEM using CMake, then I gave up and rewrote the build using
Meson in ~2 hours.  Meson is significantly better at building CMake
subprojects than CMake itself is...

## Matej Kafka note: How to use Meson with an IDE?

If your preferred IDE does not have a builtin Meson support, the easiest way
is to configure a debug build (`.\build-debug.cmd` or `make build-debug`)
and then instruct your IDE to load the `compile_commands.json` file,
symlinked from the root of the project. This is tested to work in JetBrains
CLion.

-------------------------------------------------------------------------------
Variant 2 - using qmake from QT library

1) Go to the directory src by > cd src
2) Run >qmake *.pro
3) Run >make
4) The executable is in the directory bin/nanogolem

--------------------------------------------------------------------------------
Variant 3 - using CMake

1) Go to the directory src by > cd src
2) Create directory: > mkdir build
3) Go to the directory: > cd build
4) Create Makefile: > cmake ..
5) Run make: > make
6) Executable is located in directory build
