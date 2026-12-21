# ultra-tiny

The shared base of my tiny Windows tools (ultraBattery and friends): plain Win32, no C runtime, no dependencies.

| File | What it does |
|---|---|
| `NoCrt` | The few symbols the compiler expects from a C runtime, and the exe's entry point. The tool defines `int appMain ()` |
| `Text.h` | Wide string helpers on top of kernel32 |
| `Autostart` | The "Start with Windows" entry of the running exe |
| `Updater` | Keeps the exe current from its GitHub releases: checks once a day or on demand, downloads the newer exe, puts it in place of the running one and restarts |

## Using it

Add the repository as a submodule and link the target. The sources compile inside the tool.

```
add_subdirectory (ultra-tiny)
target_link_libraries (myTool PRIVATE ultra-tiny)
```

The target brings the compile and link settings for a build without C runtime. Needs clang-cl (Visual Studio with the Clang toolset).

A tool that keeps the C runtime links only the updater:

```
add_subdirectory (ultra-tiny)
target_link_libraries (myTool PRIVATE ultra-tiny-updater)
```

## License

MIT, see [LICENSE](LICENSE).
