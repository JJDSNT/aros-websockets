# Included after every project() of an AROS build (CMAKE_PROJECT_INCLUDE).
# CMake's generic system assumes dlopen() lives in libdl; AROS has neither.
set(CMAKE_DL_LIBS "")
