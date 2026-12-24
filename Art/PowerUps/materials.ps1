$proj = (Resolve-Path "$PSScriptRoot\..\..\FootballGame.uproject").Path
$log = "$PSScriptRoot\materials.log"
Remove-Item $log -ErrorAction SilentlyContinue
& 'C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $proj -run=pythonscript "-script=$PSScriptRoot\make_materials.py" "-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities" -unattended -nosplash -nosound -AllowCommandletRendering "-abslog=$log" | Out-Null
"MATERIALS EXIT: $LASTEXITCODE"
Select-String -Path $log -Pattern 'LogPython: JF|LogPython: Error|Traceback|Fatal error|LogMaterial: (Warning|Error)|error X' | Select-Object -First 40 | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]','' }
