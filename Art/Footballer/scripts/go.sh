# Rebuilds the footballer. In Git Bash, run in order: go.sh model, go.sh anim, go.sh export, go.sh wardrobe. Then characters.ps1 imports it all.
# After changing only shapes, go.sh parts writes the body's parts again without touching the animation.
B="/c/Program Files/Blender Foundation/Blender 5.2/blender.exe"; S="$(cd "$(dirname "$0")" && pwd)"; W="$(cygpath -m "$S")"
F="Traceback|Error|  File|PART|MESH|SHEET|ACT|CHECK|EXPORT"
case "$1" in
 model) "$B" -b --factory-startup -P "$S/model.py" -- "$W" 2>&1 | grep -E "$F";;
 anim) "$B" -b "$S/footballers.blend" -P "$S/anim.py" -- "$W" 2>&1 | grep -E "$F";;
 export) "$B" -b "$S/animated.blend" -P "$S/export.py" -- "$W" 2>&1 | grep -E "$F";;
 parts) "$B" -b "$S/footballers.blend" -P "$S/export.py" -- "$W" 2>&1 | grep -E "$F";;
 wardrobe) for g in ${2:-hair face head body}; do "$B" -b --factory-startup -P "$S/wardrobe.py" -- $g 2>&1 | grep -E "$F" & done; wait;;
 shot) shift; f="$1"; o="$2"; shift 2; "$B" -b "$S/$f" -P "$S/shot.py" -- "$W/$o" "$@" 2>&1 | grep -E "$F";;
esac
