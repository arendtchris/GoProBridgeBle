# MsgAssembler unit test

This test is intentionally platform independent and can be compiled on Windows, Linux or macOS with a normal C++ compiler.

## Windows / VS Code

From the repository root:

```powershell
g++ -std=c++17 MsgAssembler.cpp UnitTests\MsgAssemblerTest.cpp -o UnitTests\MsgAssemblerTest.exe
.\UnitTests\MsgAssemblerTest.exe
```

## Test data

The BLE capture in `data.txt` is split into one header per detected message:

- `testmsg1.h` — Hardware Info response `0x3C` (92-byte assembled response)
- `testmsg2.h` — Query response `0x53` (47-byte assembled response)
- `testmsg3.h` — Query response `0x52` (270-byte assembled response)
- `testmsg4.h` — Get Available Presets protobuf response `F5 F2` (554-byte message)
- `testmsg5.h` — Query response `0x93` (47-byte assembled response)

`MsgAssemblerTest.cpp` only contains the test runner. The raw BLE packets stay in the individual `testmsg*.h` files so the test remains readable and new captures can be added independently.

`MsgAssembler` itself has no Arduino dependency. Arduino debug output is only compiled when `ARDUINO` is defined.
