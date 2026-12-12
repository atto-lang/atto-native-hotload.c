# Java FFM integration smoke

The standalone 64-bit JVM test calls the actual shared C library, allocates an actor-state arena, clones and independently modifies candidate state, and checks bounds rejection. It destroys the native handles before the library lookup arena closes.

Run with JDK 22+ (the CI target is GraalVM JDK 25 JVM, not Native Image):

```sh
cmake -S . -B build -DBUILD_SHARED_LIBS=ON -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build
javac -d build bindings/java/SharedArenaSmoke.java
java --enable-native-access=ALL-UNNAMED -cp build SharedArenaSmoke "$PWD/build/libatto_hotload.so"
```

Linux example; substitute the platform-specific library path as appropriate. The ABI is provisional, and 32-bit platforms are intentionally excluded by this smoke. No backend scheduler integration, actual compiled actor swap, or Native Image result is implied.
