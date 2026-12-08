"""CST 0.65.4: shared quest progression reporting and native dirty scans."""
from pathlib import Path
from shutil import copyfile

def edit(path,old,new,count=1):
    p=Path(path);s=p.read_text(encoding="utf-8")
    if s.count(old)!=count:
        raise RuntimeError(f"{path}: expected {count} anchors {old[:110]!r}, got {s.count(old)}")
    p.write_text(s.replace(old,new),encoding="utf-8")

root=Path("upstream/src/xrGame")
hook=root/"cst_engine_hook.hpp"
for dst in (Path("src"),root):
    copyfile("ci/cst_quest_progress.hpp",dst/"cst_quest_progress.hpp")
copyfile("ci/cst_quest_progress_test.cpp","tests/cst_quest_progress_test.cpp")
copyfile("ci/cst_quest_journal_test.cpp","tests/cst_quest_journal_test.cpp")
# Mark changes after native task actions have returned. Never call those
# actions from a network event or re-enter the task manager in its callback.
manager=root/"GametaskManager.cpp"
edit(manager,'TASK_ID g_active_task_id[eTaskTypeCount];',
    '''#include <cstdint>
namespace {
std::uint64_t cst_task_change_generation=0;
}
std::uint64_t cst_quest_generation(){return cst_task_change_generation;}
TASK_ID g_active_task_id[eTaskTypeCount];''')
edit(manager,'    t->ChangeStateCallback();\n\n    return t;',
    '    t->ChangeStateCallback();\n    ++cst_task_change_generation;\n\n    return t;')
edit(manager,'''    if (CurrentGameUI())
        CurrentGameUI()->UpdatePda();
}

void CGameTaskManager::SetTaskState(const TASK_ID& id''',
    '''    if (CurrentGameUI())
        CurrentGameUI()->UpdatePda();
    ++cst_task_change_generation;
}

void CGameTaskManager::SetTaskState(const TASK_ID& id''')
# The existing server journal transport is used unchanged. Coalesce native
# changes and preserve the periodic scan for changes outside these callbacks.
edit(hook,'#include "cst_dialogue.hpp"',
    '#include "cst_dialogue.hpp"\n#include "cst_quest_progress.hpp"\nstd::uint64_t cst_quest_generation();')
edit(hook,'    void reset_story_view(){',
    '''    cst_quest::ScanGate quest_scan_gate;
    std::chrono::steady_clock::time_point quest_last_scan{};
    std::string quest_notice="Shared quests: waiting";
    void quest_progress_console(){
        if(!story_read||!world_role||!world_role()){
            Msg("[CST quest] No current session");return;
        }
        std::vector<char> buf(cst_story::capacity);
        cst_story::Snapshot v;
        if(story_read(buf.data(),static_cast<unsigned>(buf.size()))<=0||!cst_story::parse(buf.data(),v)){
            Msg("[CST quest] Waiting for a fresh server journal");return;
        }
        const auto report=cst_quest::summarize(v);
        if(!report.available){Msg("[CST quest] Host journal unavailable");return;}
        Msg("[CST quest] Main quests: host completed=%u active=%u failed=%u unknown=%u; team matched completion=%u; journal=%s",
            report.completed,report.active,report.failed,report.unknown,report.shared_completed,
            report.host_complete?"complete":"partial");
        for(const auto& row:report.rows)
            Msg("[CST quest] %s state=%c matched=%u/%u different=%u unavailable=%u",
                row.id.c_str(),row.state,row.matched,report.total,row.different,row.unavailable);
    }
    void reset_story_view(){
        quest_scan_gate.reset();quest_last_scan={};quest_notice="Shared quests: waiting";''')
edit(hook,'        if(!story_submit||!story_read||!story_status||!world_role||now<next_story)return;\n        next_story=now+std::chrono::milliseconds(750);',
    '''        if(!story_submit||!story_read||!story_status||!world_role)return;
        const auto quest_generation=::cst_quest_generation();
        if(now<next_story&&(!quest_scan_gate.dirty(quest_generation)||
            now-quest_last_scan<std::chrono::milliseconds(250)))return;
        quest_last_scan=now;
        next_story=now+std::chrono::milliseconds(750);''')
edit(hook,'        story_local=j;const auto scan=cst_story::scan(j);if(!scan.empty())story_submit(scan.c_str());',
    '''        story_local=j;const auto scan=cst_story::scan(j);
        if(!scan.empty()&&story_submit(scan.c_str()))quest_scan_gate.consumed(quest_generation);''')
edit(hook,'story_view={};story_focus_stamp.clear();story_event_baseline=false;story_hud=" | story: waiting";return;',
    'story_view={};story_focus_stamp.clear();story_event_baseline=false;story_hud=" | story: waiting";quest_notice="Shared quests: waiting";return;')
edit(hook,'        story_view=std::move(v);',
    '''        const auto progress=cst_quest::summarize(v);
        quest_notice=progress.available?
            "Main quests: "+std::to_string(progress.shared_completed)+"/"+std::to_string(progress.completed)+" shared completions":
            "Shared quests: waiting";
        if(progress.available&&!progress.host_complete)quest_notice+=" (partial)";
        story_view=std::move(v);''')
edit(hook,'        if(cmd=="compare"){story_compare_console();return;}',
    '''        if(cmd=="progress"){quest_progress_console();return;}
        if(cmd=="compare"){story_compare_console();return;}''')
edit(hook,'list | compare | follow on | follow off | ready | unready | anchor',
    'list | compare | progress | follow on | follow off | ready | unready | anchor')
edit(hook,'            row(dialogue_notice.c_str());','            row(dialogue_notice.c_str());\n            row(quest_notice.c_str());')
with Path("CMakeLists.txt").open("a",encoding="utf-8") as f:
    f.write("\nadd_executable(cst_quest_progress_test tests/cst_quest_progress_test.cpp)\nadd_test(NAME shared_quest_progress COMMAND cst_quest_progress_test)\nadd_executable(cst_quest_journal_test tests/cst_quest_journal_test.cpp)\nadd_test(NAME shared_quest_journal COMMAND cst_quest_journal_test)\n")
edit("src/cst_server_browser.hpp",'version="0.65.3"','version="0.65.4"')
edit("src/cst_coop_menu.cpp","0.65.3","0.65.4",2)
edit(hook,'row("CLEAR SKY TOGETHER 0.65.3",','row("CLEAR SKY TOGETHER 0.65.4",')
edit(hook,"[CST 0.65.3] frame hook active:","[CST 0.65.4] frame hook active:")
for path in ("CMakeLists.txt","src/server.cpp","src/cst_launcher.cpp","src/cst_gui.cpp",*[
    f"tests/{n}_test.py" for n in ("session","living_wire","inventory","interactions","story","zone_wire",
        "checkpoint","pose_state","presence_wire","party_wire","alife_scale_wire","native_stash_wire",
        "campaign_sync_wire","dynamic_world_wire","persistent_world_wire","netopt_wire")
]):
    edit(path,"0.65.3","0.65.4")
old=Path("ci-runtime/CST_0.65.3_README.txt")
new=old.with_name("CST_0.65.4_README.txt")
new.write_text(old.read_text(encoding="utf-8").replace("0.65.3 - Shared Dialogue","0.65.4 - Shared Quest Progression",1)+"""

Shared Quest Progression: native task changes request an earlier bounded
journal scan; the team report distinguishes host completion from matching
known complete same-map journals. Use cst_story progress.
No forced task creation, completion, Lua callbacks or reward replication.
See SHARED_QUEST_PROGRESS_0654.md.
""",encoding="utf-8")
old.unlink()
p=Path("ci-runtime/CST_README.txt")
p.write_text(p.read_text(encoding="utf-8").replace("0.65.3","0.65.4",1)+
    "\n0.65.4: отчёт по общим сюжетным заданиям и ускоренная сверка после изменений квестов.\n",encoding="utf-8")
copyfile("ci/SHARED_QUEST_PROGRESS_0654.md","ci-runtime/SHARED_QUEST_PROGRESS_0654.md")
copyfile("ci/ALPHA_TEST_GUIDE.md","ci-runtime/ALPHA_TEST_GUIDE.md")
copyfile("ci/verify_beta_zip.py","ci-runtime/verify_beta_zip.py")
print("CST 0.65.4 Shared Quest Progression overlay applied")
