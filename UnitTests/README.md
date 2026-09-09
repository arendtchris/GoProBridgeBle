# MsgAssembler unit test

This test is intentionally platform independent and can be compiled on Windows, Linux or macOS with a normal C++ compiler.

## Windows / VS Code

From the repository root:

```powershell
g++ -std=c++17 MsgAssembler.cpp UnitTests\MsgAssemblerTest.cpp -o UnitTests\MsgAssemblerTest.exe
.\UnitTests\MsgAssemblerTest.exe
```

## Adding BLE packets

Edit `UnitTests/MsgAssemblerTest.cpp` and replace the placeholder packets:

```cpp
static const uint8_t packet0[] = { ... };
static const uint8_t packet1[] = { ... };
static const uint8_t packet2[] = { ... };
```

Add more packets to the `packets[]` array when required.

`MsgAssembler` itself has no Arduino dependency. Arduino debug output is only compiled when `ARDUINO` is defined.
