"""Imports Coin.png as /Game/UI/T_Coin. From the repo root, in PowerShell, with the editor closed:

& 'C:\\Program Files\\Epic Games\\UE_5.9\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe' "$PWD\\FootballGame.uproject" -run=pythonscript "-script=$PWD\\Art\\Menu\\import_coin.py" "-EnablePlugins=PythonScriptPlugin" -unattended -nosplash -nosound

It is drawn a lot smaller than it is, and mipmaps keep that smooth.
"""
import os

import unreal

SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "Menu", "Coin.png")

task = unreal.AssetImportTask()
task.filename = SOURCE
task.destination_path = "/Game/UI"
task.destination_name = "T_Coin"
task.automated = True
task.replace_existing = True
task.save = False
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

coin = unreal.load_asset("/Game/UI/T_Coin")
coin.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
coin.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
coin.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
coin.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
coin.set_editor_property("never_stream", True)
unreal.EditorAssetLibrary.save_loaded_asset(coin)
unreal.log("JF imported %dx%d" % (coin.blueprint_get_size_x(), coin.blueprint_get_size_y()))
