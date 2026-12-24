"""Creates /Game/DarkAge/Music/DA_MusicSet, the asset that says which music plays in which state, from the Music part of
Content/DarkAge/Data/Audio.json. After that, open the asset and change it by hand: it wins over the JSON.
An existing asset is left alone, so nobody's edits are lost; delete it first to start again. Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_music_set.py" -unattended -nullrhi
Tracks whose pack is not on this machine are left out, and named in the log. A state with none stays on the JSON.
"""
import json
import os

import unreal

PATH, NAME = "/Game/DarkAge/Music", "DA_MusicSet"
FULL = PATH + "/" + NAME


def enum_name(mood):
    """ExploreNight -> EXPLORE_NIGHT, as Unreal's Python names enum entries."""
    return "".join("_" + c if c.isupper() and i else c for i, c in enumerate(mood)).upper()


def build():
    if unreal.EditorAssetLibrary.does_asset_exist(FULL):
        unreal.log_warning("MUSIC SET %s is already there; left as it is." % FULL)
        return
    with open(os.path.join(unreal.Paths.project_content_dir(), "DarkAge/Data/Audio.json"), encoding="utf-8") as file:
        moods = json.load(file)["Music"]

    music_set = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.DAMusicSet, unreal.DataAssetFactory())
    states = unreal.Map(unreal.DAMusicMood, unreal.DAMusicStateCues)
    for mood in moods:
        tracks = []
        for path in mood["Tracks"]:
            sound = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
            if sound:
                tracks.append(sound)
            else:
                unreal.log_warning("MUSIC SET %s: %s is not installed" % (mood["Mood"], path))
        if not tracks:
            continue
        cues = unreal.DAMusicStateCues()
        cues.set_editor_property("tracks", tracks)
        cues.set_editor_property("volume", mood.get("Volume", 1.0))
        states[getattr(unreal.DAMusicMood, enum_name(mood["Mood"]))] = cues
    music_set.set_editor_property("states", states)
    unreal.log_warning("MUSIC SET save=%s, %d states" % (unreal.EditorAssetLibrary.save_asset(FULL), len(states)))


build()
