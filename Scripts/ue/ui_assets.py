# Builds the final UI's assets: the Noto Sans SC Light font face, the three soft washes, the volume sound classes,
# and refills the text and event tables from their CSV files. Run after the module compiles (the event table needs
# the Plate line and the font needs UEchoUITools):
# UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/ui_assets.py -unattended -nop4 -nosplash
# Pass the folder holding NotoSansSC-Light.ttf and OFL.txt in ECHO_FONT_DIR (Google Fonts, SIL OFL 1.1); without it
# the font is left as it is. Safe to rerun: the font face and textures are refilled in place, sound assets are only
# created when missing, and the two tables are refilled from Scripts/ue/data. Placeholder sounds are not touched.
# Results go to Saved/EchoUI/ui_assets.log, since the commandlet hides ordinary Python log lines.
import os
import shutil
import subprocess
import unreal

EAL = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
UI = '/Game/LEVEL/Echo/UI'
MIX = '/Game/LEVEL/Echo/Audio/Mix'
TEX_SOURCE = os.path.join(PROJECT, 'Saved', 'EchoUI')
FONT_DIR = os.environ.get('ECHO_FONT_DIR', '')
os.makedirs(TEX_SOURCE, exist_ok=True)
LOG = open(os.path.join(TEX_SOURCE, 'ui_assets.log'), 'w', encoding='utf-8')


def log(s):
    unreal.log('UIA ' + s)
    LOG.write(s + chr(10))
    LOG.flush()


# ---------------------------------------------------------------- Font
if FONT_DIR:
    # The usual font import flushes the Slate font cache, which crashes a commandlet; this C++ helper does not.
    face = unreal.EchoUITools.create_font_face_from_file(os.path.join(FONT_DIR, 'NotoSansSC-Light.ttf'), UI + '/Fonts/FontFace_UI_NotoSansSC_Light')
    log('font face %s' % (face.get_path_name() if face else 'FAILED'))
    if face:
        EAL.save_loaded_asset(face, False)
    license_dir = os.path.join(PROJECT, 'Content', 'LEVEL', 'Echo', 'UI', 'Fonts')
    os.makedirs(license_dir, exist_ok=True)
    shutil.copyfile(os.path.join(FONT_DIR, 'OFL.txt'), os.path.join(license_dir, 'OFL.txt'))
    log('license copied next to the font')
else:
    log('ECHO_FONT_DIR not set, font left as it is')

# ---------------------------------------------------------------- Washes
subprocess.run(['py', '-I', os.path.join(HERE, 'ui_textures.py'), TEX_SOURCE], check=True)
# AssetImportTask would try to open the content browser, which does not exist in a commandlet; Interchange does not.
importer = unreal.InterchangeManager.get_interchange_manager_scripted()
for name in ('T_UI_Common_InkWash_Default', 'T_UI_Menu_Wash_Default', 'T_UI_Common_Halo_Default'):
    parameters = unreal.ImportAssetParameters()
    parameters.is_automated = True
    parameters.replace_existing = True
    importer.import_asset(UI + '/Textures', unreal.InterchangeManager.create_source_data(os.path.join(TEX_SOURCE, name + '.png')), parameters)
    if hasattr(importer, 'wait_until_all_tasks_done'):
        importer.wait_until_all_tasks_done(False)
    tex = EAL.load_asset(UI + '/Textures/' + name)
    log('%s -> %s' % (name, 'ok' if tex else 'FAILED'))
    if tex:
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property('srgb', True)
        tex.set_editor_property('never_stream', True)
        EAL.save_loaded_asset(tex)

# ---------------------------------------------------------------- Volume groups
for name, cls, factory in (('SC_Echo_Music', unreal.SoundClass, unreal.SoundClassFactory),
                           ('SC_Echo_Sfx', unreal.SoundClass, unreal.SoundClassFactory),
                           ('SMX_Echo_Volume', unreal.SoundMix, unreal.SoundMixFactory)):
    path = MIX + '/' + name
    if EAL.does_asset_exist(path):
        log('%s exists' % name)
        continue
    asset = at.create_asset(name, MIX, cls, factory())
    EAL.save_loaded_asset(asset)
    log('%s created' % name)

# ---------------------------------------------------------------- Tables
for table_path, csv_name in (('/Game/LEVEL/Echo/DT_EchoText', 'EchoText.csv'), ('/Game/LEVEL/Echo/DT_EchoEvents', 'EchoEvents.csv')):
    table = EAL.load_asset(table_path)
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, os.path.join(HERE, 'data', csv_name))
    rows = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
    EAL.save_loaded_asset(table)
    log('%s csv=%s rows=%d' % (csv_name, ok, len(rows)))

log('done')
