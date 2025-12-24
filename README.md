# Conflict Monitor 3.0

A lightweight, real-time desktop application built with **C**, **Raylib**, and **libcurl** that monitors global news feeds for conflict-related updates.

## Features
- **RSS Integration**: Fetches live data from DW, BBC World News, and Lenta.ru.
- **Smart Filtering**: Automatically filters headlines and descriptions for conflict-related keywords (e.g., "war", "attack", "missile").
- **Asynchronous Loading**: Networking tasks run on a separate thread using `threads.h` to keep the UI responsive.
- **Smooth UI**: Features a custom smooth-scrolling engine and word-wrapped text rendering.

## Prerequisites
- **Clang** or **GCC**
- **Raylib** (development headers and library)
- **libcurl** (development headers and library)

## Build and Run
Compile using the following command:
```bash
clang -Wall -Wextra -std=c11 src/main.c -o target/main -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -lcurl
# Intri-front
