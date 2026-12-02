# PlatformIO pre-build script: gives build_info.cpp the git version, the build time and the
# build machine, so the boot log and the portal can tell which build runs. Only that file gets
# them, so a new value (the time changes every build) recompiles one file instead of everything.

import socket
import subprocess
from datetime import UTC, datetime

Import("env")  # noqa: F821 (provided by PlatformIO's SCons)


def git_version():
    try:
        result = subprocess.run(
            ["git", "describe", "--tags", "--always", "--dirty"],
            cwd=env.subst("$PROJECT_DIR"),  # noqa: F821
            capture_output=True,
            text=True,
            check=True,
        )
    except (OSError, subprocess.CalledProcessError):
        return "unknown"

    return result.stdout.strip()


build_defines = [
    ("MEMENTO_BUILD_VERSION", git_version()),
    ("MEMENTO_BUILD_TIME", datetime.now(UTC).strftime("%Y-%m-%d %H:%M UTC")),
    ("MEMENTO_BUILD_HOST", socket.gethostname()),
]


def with_build_info(node_env, node):
    file_env = node_env.Clone()
    file_env.Append(
        CPPDEFINES=[(name, file_env.StringifyMacro(value)) for name, value in build_defines]
    )
    return file_env.Object(node)


env.AddBuildMiddleware(with_build_info, "*/build_info.cpp")  # noqa: F821
