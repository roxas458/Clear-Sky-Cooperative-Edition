// Ephemeral mailbox, protected by bridge data mutex.
struct CstDialogueMailbox {
    csce_dialogue::Sample local;
    csce_dialogue::View remote;
    csce_dialogue::Choice clicked;
    csce_dialogue::ChoiceView remote_choice;
    Clock::time_point clicked_at{},choice_received{},last_exchange{};
    uint64_t sent_choice=0;
    Clock::time_point sampled{},received{},next{};
    unsigned self=0,host=0;
    bool enabled=false;
    std::uint64_t generation=0;
    void reset(){const auto n=generation+1;*this={};generation=n;}
} cst_dialogue_box;
bool cst_dialogue_exchange(Sock fd){
    csce_dialogue::Sample sample;
    csce_dialogue::Choice clicked;
    unsigned self=0,host=0;
    std::uint64_t generation=0;
    bool fresh=false;
    {
        std::lock_guard<std::mutex> l(data);
        const auto now=Clock::now();
        if(!cst_dialogue_box.enabled||!current_self||!current_host)return true;
        if(cst_dialogue_box.self!=current_self||cst_dialogue_box.host!=current_host){
            if(cst_dialogue_box.self||cst_dialogue_box.host){cst_dialogue_box.clicked={};cst_dialogue_box.clicked_at={};}
            cst_dialogue_box.sent_choice=0;cst_dialogue_box.last_exchange={};
            cst_dialogue_box.remote={};cst_dialogue_box.remote_choice={};cst_dialogue_box.choice_received={};cst_dialogue_box.received={};cst_dialogue_box.next={};
            cst_dialogue_box.self=current_self;cst_dialogue_box.host=current_host;
        }
        const bool urgent=cst_dialogue_box.clicked.serial>cst_dialogue_box.sent_choice&&
            now-cst_dialogue_box.clicked_at<csce_dialogue::choice_lease;
        if(now<cst_dialogue_box.next&&(!urgent||now-cst_dialogue_box.last_exchange<std::chrono::milliseconds(250)))return true;
        cst_dialogue_box.last_exchange=now;
        cst_dialogue_box.next=now+std::chrono::milliseconds(1200);
        self=current_self;host=current_host;generation=cst_dialogue_box.generation;
        sample=cst_dialogue_box.local;fresh=now-cst_dialogue_box.sampled<csce_dialogue::lease;
        if(now-cst_dialogue_box.clicked_at<csce_dialogue::choice_lease)clicked=cst_dialogue_box.clicked;
    }
    std::string reply;
    // One bounded exchange in the existing worker; no additional socket.
    if(!exchange(fd,"DIALOGCHOICE "+csce_dialogue::choice_fields(clicked),reply))return false;
    csce_dialogue::ChoiceView choice_view;
    {
        std::lock_guard<std::mutex> l(data);
        if(generation==cst_dialogue_box.generation&&self==current_self&&host==current_host&&cst_dialogue_box.enabled){
            const bool decoded=csce_dialogue::choice_decode(reply,choice_view);
            cst_dialogue_box.remote_choice=decoded&&choice_view.sender!=self?choice_view:csce_dialogue::ChoiceView{};
            cst_dialogue_box.choice_received=Clock::now();
            if(decoded&&clicked.serial>cst_dialogue_box.sent_choice)
                cst_dialogue_box.sent_choice=clicked.serial;
        }
    }
    if(fresh){
        const std::string op=self==host?"DIALOGUE ":"DIALOGUEGUEST ";
        if(!exchange(fd,op+csce_dialogue::fields(sample),reply))return false;
        // A busy guest request must not suppress receiving the host state.
        if(self==host&&reply!="OK DIALOGUE")return true;
    }
    if(!exchange(fd,"DIALOGUEREAD",reply))return false;
    csce_dialogue::View view;
    std::lock_guard<std::mutex> l(data);
    if(generation==cst_dialogue_box.generation&&self==current_self&&host==current_host&&cst_dialogue_box.enabled){
        cst_dialogue_box.remote=csce_dialogue::decode(reply,view)&&(!view.host||view.host==host)?view:csce_dialogue::View{};
        cst_dialogue_box.received=Clock::now();
    }
    return true;
}
