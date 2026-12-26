"""Imports the sounds in Art/Audio/out into /Game/Audio. Run by audio.ps1.

A track of the same name in Art/Audio/music goes in place of the made one.
"""
import glob
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ONLY = os.environ.get("JF_ONLY", "")


def bring_in(path):
    name = os.path.splitext(os.path.basename(path))[0]
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = "/Game/Audio"
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    sound = unreal.load_asset("/Game/Audio/" + name)
    is_music = name.startswith("MUS_")
    sound.set_editor_property("looping", is_music)
    group = unreal.SoundGroup.SOUNDGROUP_MUSIC if is_music else unreal.SoundGroup.SOUNDGROUP_UI if name.startswith("UI_") else unreal.SoundGroup.SOUNDGROUP_EFFECTS
    sound.set_editor_property("sound_group", group)
    if is_music:
        # Or it would stop for good once it is turned all the way down.
        sound.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
    unreal.EditorAssetLibrary.save_loaded_asset(sound)
    unreal.log("JF imported %s: %.2f s, %d channel(s)" % (name, sound.get_editor_property("duration"), sound.get_editor_property("num_channels")))


found = {}
for folder in ("out", "music"):
    for path in sorted(glob.glob(os.path.join(HERE, folder, "*.wav"))):
        found[os.path.basename(path)] = path
for path in found.values():
    if ONLY in os.path.basename(path):
        bring_in(path)
