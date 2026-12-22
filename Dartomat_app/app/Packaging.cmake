# Install rules and CPack packages of the app for Windows and Linux.
#
#   Windows: cmake --install puts Dartomat.exe and the Qt it needs (via
#            windeployqt) into one folder; cpack makes a .zip of it, and an
#            installer if Inno Setup is installed. tools/package_windows.ps1
#            runs all of it.
#   Linux:   cmake --install puts the program, its desktop entry and icons
#            into the usual places; cpack makes a .deb that uses the
#            distribution's Qt. tools/package_linux.sh runs all of it.
#
# Included from app/CMakeLists.txt.

if(NOT (WIN32 OR (UNIX AND NOT APPLE AND NOT ANDROID)))
    return()
endif()

include(GNUInstallDirs)

set(CPACK_PACKAGE_NAME "Dartomat")
set(CPACK_PACKAGE_VENDOR "Dartomat")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/JoglTech/Dartomat")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "Dartomat")
set(CPACK_PACKAGE_EXECUTABLES "Dartomat" "Dartomat")
set(CPACK_PACKAGE_DIRECTORY ${CMAKE_BINARY_DIR}/packages)

if(WIN32)
    # In bin\, where Qt's deploy script and the installer's shortcuts
    # expect it.
    install(TARGETS Dartomat RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

    # Copies the Qt libraries, plugins and QML modules next to the .exe.
    # The SQL drivers besides SQLite would need database client libraries.
    qt_generate_deploy_qml_app_script(
        TARGET Dartomat
        OUTPUT_SCRIPT dartomat_deploy_script
        NO_TRANSLATIONS
        DEPLOY_TOOL_OPTIONS --exclude-plugins qsqlodbc,qsqlpsql,qsqlmimer --no-compiler-runtime
    )
    install(SCRIPT ${dartomat_deploy_script})
    # The Visual C++ runtime (into bin\ too), so the app runs on a PC
    # without Visual Studio.
    include(InstallRequiredSystemLibraries)

    set(CPACK_GENERATOR ZIP)
    set(program_files_x86 "ProgramFiles(x86)")
    find_program(DARTOMAT_ISCC iscc
        PATHS "$ENV{${program_files_x86}}/Inno Setup 6" "$ENV{ProgramFiles}/Inno Setup 6")
    if(DARTOMAT_ISCC AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.27)
        list(APPEND CPACK_GENERATOR INNOSETUP)
        set(CPACK_INNOSETUP_EXECUTABLE ${DARTOMAT_ISCC})
    endif()
    set(CPACK_INNOSETUP_ICON_FILE ${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/dartomat.ico)
    set(CPACK_INNOSETUP_SETUP_AppId "org.dartomat.app")
    set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
    set(CPACK_INNOSETUP_CREATE_UNINSTALL_LINK ON)
    set(CPACK_INNOSETUP_PROGRAM_MENU_FOLDER ".")
    set(CPACK_INNOSETUP_RUN_EXECUTABLES "Dartomat")
    set(CPACK_INNOSETUP_ARCHITECTURE x64)
    if(DARTOMAT_WITH_LOCAL_DETECTION)
        set(CPACK_PACKAGE_FILE_NAME "Dartomat-${PROJECT_VERSION}-windows-x64-detection")
    else()
        set(CPACK_PACKAGE_FILE_NAME "Dartomat-${PROJECT_VERSION}-windows-x64")
    endif()
else()
    # Lower case, as Linux programs are named: started as "dartomat".
    set_target_properties(Dartomat PROPERTIES OUTPUT_NAME dartomat)
    install(TARGETS Dartomat RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(FILES linux/org.dartomat.app.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES resources/icons/dartomat-256.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
        RENAME org.dartomat.app.png)
    install(FILES ${PROJECT_SOURCE_DIR}/tools/icon/dartomat.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME org.dartomat.app.svg)

    set(CPACK_GENERATOR DEB)
    set(CPACK_DEBIAN_PACKAGE_NAME "dartomat")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Jakob Hinterleitner")
    set(CPACK_DEBIAN_PACKAGE_SECTION "games")
    # The Qt libraries are found by dpkg-shlibdeps; the QML modules and the
    # SQLite driver are loaded at run time, so they are listed by hand.
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_DEPENDS
        "qml6-module-qtquick, qml6-module-qtquick-controls, qml6-module-qtquick-layouts, \
qml6-module-qtquick-templates, qml6-module-qtqml-workerscript, libqt6sql6-sqlite")
    # Bluetooth needs the BlueZ daemon; without it the app still works with
    # darts entered by hand.
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "bluez")
endif()

include(CPack)
