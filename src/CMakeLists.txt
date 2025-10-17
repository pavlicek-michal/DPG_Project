cmake_minimum_required(VERSION 3.9)
project(nanogolem)

SET(SOURCE_LIBRARIES "")

###### FOR LINUX USERS, BETTER INSTALL TO THE SYSTEM VIA COMMANDS:
# sudo apt-get install libassimp-dev
# sudo apt-get install libpng16-dev

############ UNCOMMENT IF USING PROVIDED LIBRARIES
#SET(ASSIMP_DIR ../../assimp)
#SET(PNG16_DIR ../../libpng/build/native)

#INCLUDE_DIRECTORIES(${ASSIMP_DIR}/include)
#LINK_DIRECTORIES(${ASSIMP_DIR}/lib)

#SET(SOURCE_LIBRARIES  ${SOURCE_LIBRARIES} ${ASSIMP_DIR}/include/assimp/scene.h ${ASSIMP_DIR}/include/assimp/postprocess.h ${ASSIMP_DIR}/include/assimp/Importer.hpp
        #${PNG16_DIR}/include/png.h ${PNG16_DIR}/include/pngconf.h ${PNG16_DIR}/include/pnglibconf.h )
################################

SET(TARGET_LIBRARIES assimp png16)

SET(GCC_COVERAGE_COMPILE_FLAGS "-pipe -Wall -W -g -O0 -DDIRCAT=0x2f -D__UNIX__ -DCOMPILE_OPTIONS=")
SET( CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} ${GCC_COVERAGE_COMPILE_FLAGS}" )


set(CMAKE_CXX_STANDARD 11)

add_executable(nanogolem
        appcore.cpp
        appcore.h
        asds.cpp
        asds.h
        assimpparse.cpp
        assimpparse.h
        basmacr.h
        basmath.h
        basrnd.cpp
        basrnd.h
        basstr.cpp
        basstr.h
        brdfmodel.cpp
        brdfmodel.h
        camera.h
        color.cpp
        color.h
        colorfs.h
        configg.h
        configh.h
        coords3d.cpp
        coords3d.h
        dotcount.cpp
        dotcount.h
        environ.cpp
        environ.h
        errorg.cpp
        errorg.h
        hdrimg.cpp
        hdrimg.h
        hdrio.cpp
        hminfo.cpp
        hminfo.h
        light.h
        main.cpp
        Makefile
        mtwister.h
        ray.cpp
        ray.h
        rnd.h
        rt00app.cpp
        rt00app.h
        rtcore.cpp
        rtcore.h
        rtcoreca.cpp
        rtcoreca.h
        sbbox.cpp
        sbbox.h
        scene.cpp
        scene.h
        talloc.cpp
        talloc.h
        tdbvh.cpp
        tdbvh.h
        timer.cpp
        timer.h
        triangle.cpp
        triangle.h
        viewpars.cpp
        viewpars.h
        world.cpp
        world.h
        ${SOURCE_LIBRARIES}
        )

target_link_libraries(nanogolem ${TARGET_LIBRARIES})
