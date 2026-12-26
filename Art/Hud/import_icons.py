"""Imports Icons.png as /Game/UI/T_Icons. From the repo root, in PowerShell, with the editor closed:

& 'C:\\Program Files\\Epic Games\\UE_5.9\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe' "$PWD\\FootballGame.uproject" -run=pythonscript "-script=$PWD\\Art\\Hud\\import_icons.py" "-EnablePlugins=PythonScriptPlugin" -unattended -nosplash -nosound

They are drawn a lot smaller than they are, and mipmaps keep that smooth.
"""
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "Hud", "Icons.png")

task = unreal.AssetImportTask()
task.filename = SOURCE
task.destination_path = "/Game/UI"
task.destination_name = "T_Icons"
task.automated = True
task.replace_existing = True
task.save = False
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

icons = unreal.load_asset("/Game/UI/T_Icons")
icons.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
icons.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
icons.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
icons.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
icons.set_editor_property("never_stream", True)
unreal.EditorAssetLibrary.save_loaded_asset(icons)
unreal.log("JF imported %dx%d" % (icons.blueprint_get_size_x(), icons.blueprint_get_size_y()))
