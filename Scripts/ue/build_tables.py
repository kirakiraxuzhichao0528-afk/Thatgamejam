# Imports the placeholder sounds and builds the event and audio tables the game code loads by path.
# Run with ECHO_REBUILD=1 after the module compiles: UnrealEditor-Cmd.exe that.uproject -run=pythonscript -script=Scripts/ue/build_tables.py -unattended -nop4 -nosplash
# Rerunning replaces both tables and the placeholder sounds, so keep final sound assets outside the Placeholder folder.
import os
import subprocess
import unreal

# Art may have placed things by hand, so a plain run must never overwrite them.
if os.environ.get('ECHO_REBUILD') != '1':
    unreal.log_error('TWR refused: this script overwrites work done in the editor. Set ECHO_REBUILD=1 to run it on purpose.')
    raise SystemExit(1)

EAL = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE = os.path.join(PROJECT, 'Saved', 'EchoPlaceholderAudio')
AUDIO = '/Game/LEVEL/Echo/Audio/Placeholder'
FOLDER = '/Game/LEVEL/Echo'
STEMS = ('S_Stem_Base', 'S_Stem_Wind', 'S_Stem_Wood', 'S_Stem_Water')

# Row name -> what the sound is for, as the sound designer will read it.
USAGE = {
    'Stem_Base': '基础声部，全程常驻', 'Stem_Wind': '风声部分轨', 'Stem_Wood': '木声部分轨', 'Stem_Water': '水声部分轨',
    'Sfx_Interact': '机关：可交互', 'Sfx_Correct': '机关：正确', 'Sfx_Error': '机关：错误', 'Sfx_Complete': '机关：完成', 'Sfx_Hint': '15 秒无进度提示音',
    'Listen_Wind_Broken': '风铃院聆听：残缺旋律', 'Listen_Wind_Full': '风铃院完成：完整旋律',
    'Listen_Wood_Broken': '落叶院聆听：残缺旋律', 'Listen_Wood_Full': '落叶院完成：完整旋律',
    'Listen_Water_Broken': '镜水院聆听：残缺旋律', 'Listen_Water_Full': '镜水院完成：完整旋律',
    'Tree_1': '一号树音', 'Tree_2': '二号树音', 'Tree_3': '三号树音', 'Tree_4': '四号树音',
    'Tree_5': '五号树音', 'Tree_6': '六号树音', 'Tree_7': '七号树音', 'Tree_8': '八号树音',
    'Chime_1': '第一组风铃', 'Chime_2': '第二组风铃', 'Chime_3': '第三组风铃',
    'Water_ConfirmLeft': '左岸确认音', 'Water_ConfirmRight': '右岸确认音', 'Water_SideEcho': '单侧回声', 'Water_Merge': '中央汇流完成音',
    'Tower_Available': '钟楼：可交付', 'Tower_Deliver': '钟楼：交付成功', 'Tower_VoiceJoin': '钟楼：声部加入', 'Tower_Finale': '钟楼：最终合奏启动',
}


def log(s):
    unreal.log('TWR ' + s)


def csv_cell(text):
    return '"%s"' % text.replace('"', '""')


def make_table(name, struct_name, csv_path):
    path = FOLDER + '/' + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    factory = unreal.DataTableFactory()
    factory.set_editor_property('struct', unreal.load_object(None, '/Script/that.' + struct_name))
    table = at.create_asset(name, FOLDER, unreal.DataTable, factory)
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, csv_path)
    rows = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
    log('%s csv=%s rows=%d' % (name, ok, len(rows)))
    return table


# ---------------------------------------------------------------- Sounds
subprocess.run(['py', '-I', os.path.join(HERE, 'make_placeholder_audio.py'), SOURCE], check=True)
tasks = []
for f in sorted(os.listdir(SOURCE)):
    if f.endswith('.wav'):
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', os.path.join(SOURCE, f))
        t.set_editor_property('destination_path', AUDIO)
        t.set_editor_property('automated', True)
        t.set_editor_property('replace_existing', True)
        t.set_editor_property('save', True)
        tasks.append(t)
at.import_asset_tasks(tasks)
log('imported %d of %d sounds' % (len(EAL.list_assets(AUDIO)), len(tasks)))

for name in STEMS:
    wave = unreal.load_asset(AUDIO + '/' + name)
    wave.set_editor_property('looping', True)
    # A silent stem must keep its place in time, not stop and restart out of step.
    wave.set_editor_property('virtualization_mode', unreal.VirtualizationMode.PLAY_WHEN_SILENT)
    log('%s seconds %.3f' % (name, wave.get_editor_property('duration')))

# ---------------------------------------------------------------- Tables
audio_csv = os.path.join(PROJECT, 'Saved', 'EchoAudio.generated.csv')
with open(audio_csv, 'w', encoding='utf-8-sig', newline='\n') as f:
    f.write('---,Sound,Usage\n')
    for key, usage in USAGE.items():
        asset = 'S_' + key
        reference = '%s/%s.%s' % (AUDIO, asset, asset)
        missing = not EAL.does_asset_exist(AUDIO + '/' + asset)
        if missing:
            log('no sound for ' + key)
        f.write('%s,%s,%s\n' % (key, '' if missing else reference, csv_cell(usage)))
make_table('DT_EchoAudio', 'EchoAudioRow', audio_csv)
events = make_table('DT_EchoEvents', 'EchoEventRow', os.path.join(HERE, 'data', 'EchoEvents.csv'))

unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
log('tables saved')
