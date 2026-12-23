"""Creates /Game/DarkAge/Renown/DA_RenownSettings, the asset that holds every renown value, from the defaults in C++.
An asset that exists is left as it is, so tuning is never lost. Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_renown_settings.py" -unattended -nullrhi
"""
import unreal

PATH = "/Game/DarkAge/Renown"
NAME = "DA_RenownSettings"

if unreal.EditorAssetLibrary.does_asset_exist(PATH + "/" + NAME):
    unreal.log_warning("RENOWN kept %s" % NAME)
elif unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.DARenownSettings, unreal.DataAssetFactory()):
    unreal.log_warning("RENOWN save %s=%s" % (NAME, unreal.EditorAssetLibrary.save_asset(PATH + "/" + NAME, False)))
else:
    unreal.log_error("RENOWN could not create %s" % NAME)
