#!/usr/bin/env bash
set -euo pipefail

# Compila el SDK oficial de Google Cardboard desde el repositorio oficial de Google
# y prepara el AAR, cardboard.h y libGfxPluginCardboard.so para app/CMakeLists.txt.

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
CARDBOARD_DIR="${PROJECT_DIR}/third_party/cardboard"
CARDBOARD_TAG="v1.29.0"

echo "==> Preparando Google Cardboard SDK (${CARDBOARD_TAG})..."
mkdir -p "${PROJECT_DIR}/third_party"

if [ ! -d "${CARDBOARD_DIR}/.git" ]; then
  git clone --depth 1 --branch "${CARDBOARD_TAG}" https://github.com/googlevr/cardboard.git "${CARDBOARD_DIR}"
fi

echo "==> Compilando :sdk:assembleRelease del SDK oficial de Google Cardboard..."
(
  cd "${CARDBOARD_DIR}"
  chmod +x ./gradlew
  ./gradlew :sdk:assembleRelease --no-daemon
)

SDK_AAR="${CARDBOARD_DIR}/sdk/build/outputs/aar/sdk-release.aar"
if [ ! -f "${SDK_AAR}" ]; then
  echo "ERROR: No se encontró ${SDK_AAR}" >&2
  exit 1
fi

echo "==> Instalando AAR, cardboard.h y librerías nativas (.so)..."
mkdir -p "${PROJECT_DIR}/app/libs"
mkdir -p "${PROJECT_DIR}/app/libraries/include"
mkdir -p "${PROJECT_DIR}/app/libraries/jni"

cp "${SDK_AAR}" "${PROJECT_DIR}/app/libs/cardboard-sdk.aar"
cp "${CARDBOARD_DIR}/sdk/include/cardboard.h" "${PROJECT_DIR}/app/libraries/include/cardboard.h"

TMP_UNZIP="$(mktemp -d)"
unzip -q -o "${SDK_AAR}" "jni/*" -d "${TMP_UNZIP}"
cp -r "${TMP_UNZIP}/jni/"* "${PROJECT_DIR}/app/libraries/jni/"
rm -rf "${TMP_UNZIP}"

echo "==> Google Cardboard SDK listo:"
ls -la "${PROJECT_DIR}/app/libs/cardboard-sdk.aar"
ls -la "${PROJECT_DIR}/app/libraries/include/cardboard.h"
find "${PROJECT_DIR}/app/libraries/jni" -name "*.so"
