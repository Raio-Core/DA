"""Creates the two hit feedback assets in /Game/DarkAge/Combat, if they are missing:
  DA_CombatFeedback   every hit feedback value (hit stop, shake, numbers, effects), starting from the defaults in C++
  DT_DamageNumbers    damage number colour, size and motion per damage type, from Data/Combat/DamageNumbers.csv
Assets that exist are left as they are, so tuning is never lost. Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_combat_feedback.py" -unattended -nullrhi
"""
import os
import unreal

PATH = "/Game/DarkAge/Combat"
CSV = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Data", "Combat", "DamageNumbers.csv")


def create(name, asset_class, factory):
    """The new asset, or None if there is one already."""
    if unreal.EditorAssetLibrary.does_asset_exist(PATH + "/" + name):
        unreal.log_warning("COMBAT FEEDBACK kept %s" % name)
        return None
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PATH, asset_class, factory)


def save(name):
    unreal.log_warning("COMBAT FEEDBACK save %s=%s" % (name, unreal.EditorAssetLibrary.save_asset(PATH + "/" + name, False)))


factory = unreal.DataTableFactory()
factory.set_editor_property("struct", unreal.DADamageNumberRow.static_struct())
table = create("DT_DamageNumbers", unreal.DataTable, factory)
if table:
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, CSV):
        unreal.log_error("COMBAT FEEDBACK could not read %s" % CSV)
    save("DT_DamageNumbers")

if create("DA_CombatFeedback", unreal.DACombatFeedbackDataAsset, unreal.DataAssetFactory()):
    save("DA_CombatFeedback")
