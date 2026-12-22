# writes the text of a file in a C++ constant: cmake -D INPUT=... -D OUTPUT=... -P embed_text.cmake
file(READ "${INPUT}" TEXT)
file(WRITE "${OUTPUT}"
  "#include \"codegen/runtime_text.h\"\n\nconst char *const runtime_text = R\"runtime(${TEXT})runtime\";\n")
