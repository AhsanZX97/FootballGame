$proj = (Resolve-Path "$PSScriptRoot\..\..\..\FootballGame.uproject").Path
$env:JF_FBX = "$PSScriptRoot/out".Replace('\','/')
$log = "$PSScriptRoot\characters.log"
Remove-Item $log -ErrorAction SilentlyContinue
& 'C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $proj -run=pythonscript "-script=$PSScriptRoot\make_characters.py" "-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities" -unattended -nosplash -nosound -AllowCommandletRendering "-abslog=$log" | Out-Null
"CHARACTERS EXIT: $LASTEXITCODE"
Select-String -Path $log -Pattern 'LogPython: JF|LogPython: Error|Traceback|Fatal error|LogFbx: (Warning|Error)' | Select-Object -First 70 | ForEach-Object { $_.Line -replace '^\[.*?\]\[.*?\]','' }
