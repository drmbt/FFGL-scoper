if(APPLE)
    add_library(ffgl-plugin-rgbparade MODULE RGBParade.h RGBParade.cpp)
    set_target_properties(ffgl-plugin-rgbparade PROPERTIES
        BUNDLE TRUE
        BUNDLE_EXTENSION "bundle"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/../../../build/osx/FFGLPlugin-Info.plist"
        PREFIX ""
        SUFFIX ".bundle"
        OUTPUT_NAME "RGBParade"
    )
    target_link_libraries(ffgl-plugin-rgbparade PRIVATE
        ffgl::sdk
        "-framework OpenGL"
        "-framework Cocoa"
    )
else()
    # On Windows, build as SHARED (DLL)
    add_library(ffgl-plugin-rgbparade SHARED RGBParade.h RGBParade.cpp)
    set_target_properties(ffgl-plugin-rgbparade PROPERTIES
        PREFIX ""
        SUFFIX ".dll"
        OUTPUT_NAME "RGBParade"
    )
    target_link_libraries(ffgl-plugin-rgbparade PRIVATE ffgl::sdk)
endif()

install(
    TARGETS     ffgl-plugin-rgbparade
    EXPORT      ffgl-plugin-rgbparade-targets
    DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
