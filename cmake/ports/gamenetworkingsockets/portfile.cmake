# With the dynamic CRT, upstream otherwise expects DLL imports for protobuf
# even though the triplet builds static dependencies.
set(VCPKG_CMAKE_CONFIGURE_OPTIONS "-DProtobuf_USE_STATIC_LIBS=ON")
include("${VCPKG_ROOT_DIR}/ports/gamenetworkingsockets/portfile.cmake")
