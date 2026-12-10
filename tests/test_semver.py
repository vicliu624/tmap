"""Keep installed-package compatibility aligned with the 0.x minor boundary."""
from pathlib import Path
import subprocess
import sys

cmake, binary = sys.argv[1:]
binary = Path(binary)
version_file = (binary / 'tmapConfigVersion.cmake').as_posix()
script = binary / 'check-semver.cmake'
lines = []
for version, compatible in [('0.2.0', False), ('0.3.0', True), ('0.3.1', False), ('0.4.0', False), ('1.0.0', False)]:
    major, minor, patch = version.split('.')
    lines.extend([f'set(PACKAGE_FIND_VERSION "{version}")', f'set(PACKAGE_FIND_VERSION_MAJOR {major})',
                  f'set(PACKAGE_FIND_VERSION_MINOR {minor})', f'set(PACKAGE_FIND_VERSION_PATCH {patch})',
                  f'include("{version_file}")',
                  f'if({"NOT " if compatible else ""}PACKAGE_VERSION_COMPATIBLE)',
                  f'  message(FATAL_ERROR "Unexpected compatibility for {version}")', 'endif()'])
script.write_text('\n'.join(lines) + '\n', encoding='utf-8')
subprocess.run([cmake, '-P', str(script)], check=True)
