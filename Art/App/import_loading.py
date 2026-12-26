"""Imports T_Loading.png as /Game/UI/T_Loading. From the repo root, in PowerShell, with the editor closed:

& 'C:\\Program Files\\Epic Games\\UE_5.9\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe' "$PWD\\FootballGame.uproject" -run=pythonscript "-script=$PWD\\Art\\App\\import_loading.py" "-EnablePlugins=PythonScriptPlugin" -unattended -nosplash -nosound

Its sides are multiples of 4, or it could not be compressed.
"""
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "App", "T_Loading.png")

task = unreal.AssetImportTask()
task.filename = SOURCE
task.destination_path = "/Game/UI"
task.destination_name = "T_Loading"
task.automated = True
task.replace_existing = True
task.save = False
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

picture = unreal.load_asset("/Game/UI/T_Loading")
picture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
picture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
picture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
picture.set_editor_property("never_stream", True)
unreal.EditorAssetLibrary.save_loaded_asset(picture)
unreal.log("JF imported %dx%d" % (picture.blueprint_get_size_x(), picture.blueprint_get_size_y()))
