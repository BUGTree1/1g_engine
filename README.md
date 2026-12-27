<img style="display: block; margin: auto;" width="200" height="200" src="assets/1G_Engine.png" alt="icon" />

> [!CAUTION]
> THIS PROJECT ONLY JUST STARTED! NONE OF ADVERTISED FUNCTIONS ARE WORKING!

> [!WARNING]
> This is absolutely not production ready this is only hobbyist project

# :feather: 1G Engine

A game engine that:
1. Is as light as **1 gram**.
2. Is written in ***pure*** **C**  with SDL3.
3. Is cross-platform (Windows, Linux, MacOS, Android).
4. Supports Vulkan 1.2 (with minimal extensions so it should work on mobile phones and old computers).
5. Has a GUI scene editor.
6. Supports natively games written in C or C++ (and also other languages through dynamic libraries).
7. Can build the game:
    1. into one static executable file without any dependencies with all assets baked in.
    2. without any unnecessary functions making the executable smaller.

## Dependencies

[SDL3](https://www.libsdl.org/)

## Quick Start

```console
$ make -j$(nproc) run
```

or

```console
$ make -j$(nproc)
$ ./out/1g_engine
```
