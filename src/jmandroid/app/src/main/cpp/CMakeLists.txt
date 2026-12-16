# The engine, the shared core and their JNI face, as libjmandroid.so
cmake_minimum_required(VERSION 3.22)
project(jmandroid CXX)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../../../../jmlib jmlib)

add_library(jmandroid SHARED jni.cpp)
target_link_libraries(jmandroid PRIVATE jmlib jmcore GLESv3 log)
