# Lua for ArkOS

Lua 5.4.8 core and auxiliary API from [lua.org](https://www.lua.org/ftp/lua-5.4.8.tar.gz), SHA-256 `4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae`. Copyright © 1994–2025 Lua.org, PUC-Rio. See the MIT license at the end of [lua.h](src/lua.h).

The build omits the standard libraries, CLI, compiler executable and library initializer. `luaconf.h` selects 32-bit integers and floats and limits nested C calls to 24. The ArkOS bindings load only text and register individual capabilities. No platform-specific Lua binary is required.
