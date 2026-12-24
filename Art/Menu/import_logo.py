"""Imports Logo.png as /Game/UI/T_Logo. From the repo root, in PowerShell, with the editor closed:

& 'C:\\Program Files\\Epic Games\\UE_5.9\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe' "$PWD\\FootballGame.uproject" -run=pythonscript "-script=$PWD\\Art\\Menu\\import_logo.py" "-EnablePlugins=PythonScriptPlugin" -unattended -nosplash -nosound

Logo.png is 2048x1024 with clear space around the logo: power-of-two sizes get mipmaps, which keep it smooth when scaled down.
"""
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "Menu", "Logo.png")

task = unreal.AssetImportTask()
task.filename = SOURCE
task.destination_path = "/Game/UI"
task.destination_name = "T_Logo"
task.automated = True
task.replace_existing = True
task.save = False
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

logo = unreal.load_asset("/Game/UI/T_Logo")
logo.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
logo.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
logo.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
logo.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
logo.set_editor_property("never_stream", True)
unreal.EditorAssetLibrary.save_loaded_asset(logo)
unreal.log("JF imported %dx%d" % (logo.blueprint_get_size_x(), logo.blueprint_get_size_y()))
