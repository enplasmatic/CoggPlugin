#!/bin/sh
set -euo pipefail

if [[ "${CONFIGURATION}" == "Debug" ]]; then
  destinationPath="${HOME}/Library/Audio/Plug-Ins/Components/$(basename "${TARGET_BUILD_DIR}/${WRAPPER_NAME:-${EXECUTABLE_NAME}}")"
fi

if [[ "${CONFIGURATION}" == "Release" ]]; then
  destinationPath="${HOME}/Library/Audio/Plug-Ins/Components/$(basename "${TARGET_BUILD_DIR}/${WRAPPER_NAME:-${EXECUTABLE_NAME}}")"
fi

if [[ -n "${destinationPath-}" ]]; then
  echo Running rm -rf \"${destinationPath}\"
  rm -rf "${destinationPath}"
  echo Running ditto \"${TARGET_BUILD_DIR}/${WRAPPER_NAME:-${EXECUTABLE_NAME}}\" \"${destinationPath}\"
  ditto "${TARGET_BUILD_DIR}/${WRAPPER_NAME:-${EXECUTABLE_NAME}}" "${destinationPath}"
fi

