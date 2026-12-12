# PSP SDK Development Container
#
# Usage:
#   docker build -t pspalatro-dev -f .devcontainer/Dockerfile .
#   docker run --rm -v $(pwd):/src pspalatro-dev make
#
# Or use with VS Code Remote - Containers:
#   Open folder in container (Ctrl+Shift+P > "Reopen in Container")
FROM ghcr.io/pspdev/pspsdk:latest

# Install additional build dependencies
RUN apk update && apk add --no-cache \
    libzip-dev \
    libvorbis-dev \
    xz-dev \
    make \
    gcc \
    git \
    build-base \
    linux-headers \
    && echo "=== Checking zip.h ===" \
    && find /usr -name "zip.h" 2>/dev/null \
    && ls /usr/include/zip.h 2>/dev/null || echo "zip.h not in standard location"

# Set working directory
WORKDIR /src

# Default command: build the EBOOT
CMD ["make"]