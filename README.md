# GameBOX official EA plugin

EA integration for Windows x64 using [GameBOX Plugin API 1](https://github.com/orhangazi/gamebox-plugin-sdk). EA app handles game installations and launches. The package uses the GameBOX Qt runtime and TLS plugins.

## Build and test

Use Visual Studio 2022, CMake and Qt 6.8.3 MSVC x64 (Core and Network). Set CMAKE_PREFIX_PATH to the Qt installation and add its bin directory to PATH.

~~~powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
python test_package.py build/Release/ea/plugin.exe
cpack --config build/CPackConfig.cmake -C Release -B build
~~~

The smoke test uses temporary installer records and checks EA app URIs without opening them. GameBOX integration tests build a separate executable with GAMEBOX_EA_FIXTURE for simulated login and pagination. Keep that flag off for distribution.

## Integration

The host supplies GAMEBOX_EA_CLIENT_ID at host build time for browser sign-in. The registered callback is http://127.0.0.1:43879/ea/callback. Local scanning works without OAuth configuration. OAuth.h constructs the PKCE login request. The host checks the callback state before passing the code and verifier to authenticate over stdin.

Each request runs in its own process. The host holds a fresh 65536-byte QSharedMemory segment named gamebox-ea- followed by 32 random hexadecimal digits. The session parameter identifies the segment for authenticate and getLibrary. Disconnect releases the session. Never log request payloads or session contents.

The host uses Installations.h for folder discovery and installation polling. getInstalledGames reads local EA installer XML. getLibrary retrieves the PC library and returns offer IDs for matching only after all pages succeed. The host confirms installation and opens the returned origin2 URI.
