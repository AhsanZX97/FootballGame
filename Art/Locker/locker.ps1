# Imports what wardrobe.py sculpted, the two textures and the materials. Close the editor first. Pass materials to leave the meshes alone, or part of their names to bring in only those.
param([string]$Only = '')
$proj = (Resolve-Path "$PSScriptRoot\..\..\FootballGame.uproject").Path
$env:JF_FBX = (Resolve-Path "$PSScriptRoot\..\Footballer\scripts\out").Path.Replace('\','/')
$env:JF_ONLY = $Only
$log = "$PSScriptRoot\locker.log"
Remove-Item $log -ErrorAction SilentlyContinue
& 'C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $proj -run=pythonscript "-script=$PSScriptRoot\make_locker.py" "-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities" -unattended -nosplash -nosound -AllowCommandletRendering "-abslog=$log" | Out-Null
"LOCKER EXIT: $LASTEXITCODE"
Select-String -Path $log -Pattern 'LogPython: JF|LogPython: Error|Traceback|Fatal error|LogFbx: (Warning|Error)|LogMaterial: (Warning|Error)|error X|Failed to compile' | Select-Object -First 120 | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]','' }
