# Makes the sound effects and the stand-in music, and imports them into Content/Audio. Close the editor first. Pass part of a name to bring in only those, such as -Only Kick or -Only MUS_Menu.
param([string]$Only = '')
$proj = (Resolve-Path "$PSScriptRoot\..\..\FootballGame.uproject").Path
python "$PSScriptRoot\make_sounds.py" $Only
if (-not $Only -or 'MUS_Menu', 'MUS_Match' -like "*$Only*") { python "$PSScriptRoot\make_music.py" }
$env:JF_ONLY = $Only
$log = "$PSScriptRoot\audio.log"
Remove-Item $log -ErrorAction SilentlyContinue
& 'C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $proj -run=pythonscript "-script=$PSScriptRoot\import_sounds.py" "-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities" -unattended -nullrhi -nosplash -nosound "-abslog=$log" | Out-Null
"AUDIO EXIT: $LASTEXITCODE"
Select-String -Path $log -Pattern 'LogPython: JF|LogPython: Error|Traceback|Fatal error' | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]','' }
