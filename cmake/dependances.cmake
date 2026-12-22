include(FetchContent)

FetchContent_Declare(pugixml
  URL https://github.com/zeux/pugixml/releases/download/v1.16/pugixml-1.16.tar.gz
  URL_HASH SHA256=4cee1ca4aad395170f4c7a07824f3bdd41f28316c6e1e1090a1425b278ec0b4b)
FetchContent_Declare(miniz
  URL https://github.com/richgel999/miniz/releases/download/3.1.1/miniz-3.1.1.zip
  URL_HASH SHA256=cb28402bb2af93bdc331b60d16807e89727d1712a2d0a7ba0cac79a3e406fe40)
FetchContent_MakeAvailable(pugixml miniz)

# l'archive de miniz n'a pas de CMakeLists.txt
add_library(miniz STATIC ${miniz_SOURCE_DIR}/miniz.c)
target_include_directories(miniz SYSTEM PUBLIC ${miniz_SOURCE_DIR})
