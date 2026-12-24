"""Creates the four damage tables in /Game/DarkAge/Combat from Data/Combat/*.csv, if they are missing:
  DT_DamageTypes           damage scale and minor type of each damage type
  DT_ArmourResistances     what bare skin, cloth, leather, mail and plate resist
  DT_BodyResistances       what flesh, hide, bone and wood resist
  DT_CreatureResistances   what single enemies and factions resist on top
Tables that exist are left as they are, so tuning is never lost. Editor CLOSED:
  UnrealEditor-Cmd.exe DA.uproject -run=pythonscript "-script=D:/path/to/DA/scripts/editor/build_damage_tables.py" -unattended -nullrhi
"""
import os
import unreal

PATH = "/Game/DarkAge/Combat"
DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Data", "Combat")


def build(name, row, csv):
    asset = PATH + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(asset):
        unreal.log_warning("DAMAGE TABLES kept %s" % name)
        return
    factory = unreal.DataTableFactory()
    factory.set_editor_property("struct", row.static_struct())
    table = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, PATH, unreal.DataTable, factory)
    # Never save an empty table: the game would take an empty creature table at its word.
    if not table or not unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, os.path.join(DATA, csv)):
        unreal.log_error("DAMAGE TABLES could not make %s from %s" % (name, csv))
        return
    unreal.log_warning("DAMAGE TABLES save %s=%s" % (name, unreal.EditorAssetLibrary.save_asset(asset, False)))


build("DT_DamageTypes", unreal.DADamageTypeRow, "DamageTypes.csv")
build("DT_ArmourResistances", unreal.DAResistanceRow, "ArmourResistances.csv")
build("DT_BodyResistances", unreal.DAResistanceRow, "BodyResistances.csv")
build("DT_CreatureResistances", unreal.DAResistanceRow, "CreatureResistances.csv")
