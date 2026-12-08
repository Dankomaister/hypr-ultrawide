#!/usr/bin/env python3
"""Read-only preflight for a local build and the currently selected Hyprland instance."""
import json
import os
import shlex
import subprocess
import sys


def output(args, **kwargs):
    return subprocess.check_output(args, text=True, **kwargs).strip()


def main():
    supported = "0.57.2"
    revision = "11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947"
    pkg_config = shlex.split(os.environ.get("PKG_CONFIG", "pkg-config"))
    compiler = shlex.split(os.environ.get("CXX", "g++"))
    version = output([*pkg_config, "--modversion", "hyprland"])
    flags = shlex.split(output([*pkg_config, "--cflags", "hyprland"]))
    definitions = output([*compiler, *flags, "-dM", "-E", "-x", "c++", "-"],
                         input="#include <hyprland/src/version.h>\n")
    macros = {}
    for line in definitions.splitlines():
        parts = line.split(maxsplit=2)
        if len(parts) == 3:
            macros[parts[1]] = parts[2].strip('"')

    # Match the header API's __hyprland_api_get_client_hash() convention.
    abi = macros["GIT_COMMIT_HASH"]
    for field, library in [("aq", "AQUAMARINE"), ("hu", "HYPRUTILS"),
                           ("hg", "HYPRGRAPHICS"), ("hc", "HYPRCURSOR"), ("hlg", "HYPRLANG")]:
        abi += "_" + field + "_" + macros[library + "_VERSION"].rsplit(".", 1)[0]
    installed = json.loads(output(["Hyprland", "--version-json"]))
    running = json.loads(output(["hyprctl", "-j", "version"]))
    print(f"Headers    {version}  {abi}")
    print(f"Installed  {installed['version']}  {installed['abiHash']}")
    print(f"Running    {running['version']}  {running['abiHash']}")
    if not (version == installed["version"] == running["version"] == supported
            and macros["GIT_COMMIT_HASH"] == revision and abi == installed["abiHash"] == running["abiHash"]):
        sys.exit("Mismatch. Use the supported Omarchy packages and matching headers before building or loading.")
    print("Matching target and ABI. The native loader will also check the built plugin.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, ValueError, subprocess.SubprocessError) as err:
        sys.exit(f"Could not verify the local build environment: {err}")
