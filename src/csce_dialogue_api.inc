int cst_dialogue_submit(const char* fields){
    if(!fields)return 0;
    const std::string text(fields);
    if(text.size()>csce_dialogue::wire_limit)return 0;
    std::istringstream in(text);csce_dialogue::Sample sample;
    if(!csce_dialogue::parse(in,sample))return 0;
    std::lock_guard<std::mutex> l(data);
    if(stop)return 0;
    cst_dialogue_box.local=sample;cst_dialogue_box.sampled=Clock::now();cst_dialogue_box.enabled=true;
    return 1;
}
int cst_dialogue_read(char* output,unsigned capacity){
    std::lock_guard<std::mutex> l(data);
    if(!cst_dialogue_box.enabled||cst_dialogue_box.self!=current_self||cst_dialogue_box.host!=current_host||
       Clock::now()-cst_dialogue_box.received>=csce_dialogue::lease)
        return copy_world(csce_dialogue::encode({}),output,capacity);
    return copy_world(csce_dialogue::encode(cst_dialogue_box.remote),output,capacity);
}

int cst_dialogue_choice_submit(const char* fields){
    if(!fields)return 0;
    const std::string text(fields);if(text.size()>csce_dialogue::wire_limit)return 0;
    std::istringstream in(text);csce_dialogue::Choice choice;
    if(!csce_dialogue::choice_parse(in,choice))return 0;
    std::lock_guard<std::mutex> l(data);
    if(stop)return 0;
    if(choice.serial&&choice.serial<=cst_dialogue_box.sent_choice)return 1;
    if(choice.serial&&cst_dialogue_box.clicked.serial>choice.serial)return 1;
    if(choice.serial&&choice.serial==cst_dialogue_box.clicked.serial&&
       csce_dialogue::choice_fields(choice)!=csce_dialogue::choice_fields(cst_dialogue_box.clicked))return 0;
    if(choice.serial!=cst_dialogue_box.clicked.serial){
        cst_dialogue_box.clicked=choice;cst_dialogue_box.clicked_at=Clock::now();
    }
    return 1;
}
int cst_dialogue_choice_read(char* output,unsigned capacity){
    std::lock_guard<std::mutex> l(data);
    if(!cst_dialogue_box.enabled||cst_dialogue_box.self!=current_self||cst_dialogue_box.host!=current_host||
       Clock::now()-cst_dialogue_box.choice_received>=csce_dialogue::lease)
        return copy_world(csce_dialogue::choice_encode({}),output,capacity);
    return copy_world(csce_dialogue::choice_encode(cst_dialogue_box.remote_choice),output,capacity);
}
