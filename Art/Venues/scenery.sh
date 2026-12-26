# Models the scenery into out/. In Git Bash: scenery.sh, or scenery.sh Tree Bush for only those. Then venues.ps1 imports it.
B="/c/Program Files/Blender Foundation/Blender 5.2/blender.exe"; S="$(cygpath -m "$(cd "$(dirname "$0")" && pwd)")"
"$B" -b --factory-startup -P "$S/scenery.py" -- "$@" 2>&1 | grep -E "Traceback|Error|  File|MESH|SHEET"
