#!/usr/bin/env bash
set -euo pipefail

APP_NAME="tinytiler"
BIN_NAME="tinytiler"
PREFIX_DEFAULT="/usr/local"
BUILD_DIR="build"

# If you want to "sudo ninja -C build install" into /usr/local:
DO_INSTALL=1

# Optional: also install weston for safe nested testing
INSTALL_WESTON=1

# Allow: PREFIX=/opt ./install.sh
PREFIX="${PREFIX:-$PREFIX_DEFAULT}"

echo "[$APP_NAME] Install script starting..."
echo "[$APP_NAME] PREFIX=${PREFIX}"
echo "[$APP_NAME] DO_INSTALL=${DO_INSTALL}  INSTALL_WESTON=${INSTALL_WESTON}"
echo

need_cmd() { command -v "$1" >/dev/null 2>&1; }

install_arch() {
  echo "[$APP_NAME] Detected Arch (pacman). Installing deps..."

  # Core build + runtime deps for wlroots subproject + tinytiler
  sudo pacman -S --needed --noconfirm \
    git \
    base-devel \
    gcc \
    pkgconf \
    meson \
    ninja \
    wayland \
    wayland-protocols \
    libxkbcommon \
    pixman \
    libinput \
    libdrm \
    seatd \
    mesa

  # Nice-to-have tools / compatibility
  sudo pacman -S --needed --noconfirm \
    wayland-utils \
    xorg-xwayland \
    ccache || true

  if [[ "${INSTALL_WESTON}" == "1" ]]; then
    sudo pacman -S --needed --noconfirm weston || true
  fi

  echo
  echo "[$APP_NAME] Arch deps installed."
}

install_debian() {
  echo "[$APP_NAME] Detected Debian/Ubuntu (apt). Installing deps..."
  sudo apt-get update

  sudo apt-get install -y \
    git \
    build-essential \
    pkg-config \
    meson \
    ninja-build \
    wayland-protocols \
    libwayland-dev \
    libxkbcommon-dev \
    libpixman-1-dev \
    libinput-dev \
    libdrm-dev \
    libseat-dev \
    libegl1-mesa-dev \
    libgbm-dev

  # Optional extras
  sudo apt-get install -y \
    xwayland \
    wayland-utils \
    ccache || true

  if [[ "${INSTALL_WESTON}" == "1" ]]; then
    sudo apt-get install -y weston || true
  fi

  echo
  echo "[$APP_NAME] Debian/Ubuntu deps installed."
}

ensure_seatd() {
  # seatd is required if you want to run as a real compositor from TTY (non-nested)
  # Nested testing via weston works without it.
  if command -v systemctl >/dev/null 2>&1; then
    if systemctl list-unit-files 2>/dev/null | grep -q '^seatd\.service'; then
      echo "[$APP_NAME] Enabling seatd..."
      sudo systemctl enable --now seatd || true
      if getent group seat >/dev/null 2>&1; then
        if id -nG "$USER" | tr ' ' '\n' | grep -qx seat; then
          echo "[$APP_NAME] User already in 'seat' group."
        else
          echo "[$APP_NAME] Adding user to 'seat' group (log out/in required)..."
          sudo usermod -aG seat "$USER" || true
        fi
      fi
    fi
  fi
}

build_project() {
  echo "[$APP_NAME] Building..."
  rm -rf "${BUILD_DIR}"
  meson setup "${BUILD_DIR}" --prefix="${PREFIX}"
  ninja -C "${BUILD_DIR}"

  echo
  echo "[$APP_NAME] Build OK: ${BUILD_DIR}/${BIN_NAME}"

  if [[ "${DO_INSTALL}" == "1" ]]; then
    echo "[$APP_NAME] Installing to ${PREFIX} (sudo)..."
    sudo ninja -C "${BUILD_DIR}" install
    echo "[$APP_NAME] Installed binary: ${PREFIX}/bin/${BIN_NAME}"
  else
    echo "[$APP_NAME] Skipping install (DO_INSTALL=0)."
  fi
}

post_notes() {
  echo
  echo "[$APP_NAME] Done."
  echo
  echo "Run (safe nested test):"
  echo "  weston --socket=weston-test &"
  echo "  WAYLAND_DISPLAY=weston-test ${BIN_NAME}"
  echo
  echo "Run as real compositor (TTY):"
  echo "  ${BIN_NAME}"
  echo
  echo "If you enabled seatd + added yourself to seat group, log out/in once."
}

main() {
  if need_cmd pacman; then
    install_arch
  elif need_cmd apt-get; then
    install_debian
  else
    echo "[$APP_NAME] Unsupported distro (need pacman or apt-get)."
    exit 1
  fi

  ensure_seatd
  build_project
  post_notes
}

main "$@"
