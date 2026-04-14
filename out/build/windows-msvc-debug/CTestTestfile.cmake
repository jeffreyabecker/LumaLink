# CMake generated Testfile for 
# Source directory: C:/ode/pled
# Build directory: C:/ode/pled/out/build/windows-msvc-debug
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test([=[lumalink_native_tests]=] "C:/ode/pled/out/build/windows-msvc-debug/lumalink_native_tests.exe")
set_tests_properties([=[lumalink_native_tests]=] PROPERTIES  _BACKTRACE_TRIPLES "C:/ode/pled/CMakeLists.txt;509;add_test;C:/ode/pled/CMakeLists.txt;0;")
subdirs("_deps/lumalink_dep_lumawave-build")
subdirs("_deps/lumalink_dep_lumalink_platform-build")
subdirs("_deps/lumalink_dep_lumalink_json-build")
subdirs("_deps/llhttp")
