# PSP-latro Dev Container

This folder contains a Docker-based development environment for PSP-latro.

## Quick Start

### Build the Docker image
```bash
docker build -t psp-latro-dev -f .devcontainer/Dockerfile .
```

### Build the project inside the container
```bash
docker run --rm -v $(pwd):/src psp-latro-dev make
```

### Open in VS Code (Remote - Containers)
1. Open the project folder in VS Code
2. Press `Ctrl+Shift+P` → "Reopen in Container"
3. The container will build automatically on first open

## What's included
- **PSPSDK** toolchain (psp-gcc, psp-fixup-imports, psp-strip, etc.)
- **libzip** for archive reading
- **libvorbis** for audio
- **liblzma** for compression
- **stb** libraries