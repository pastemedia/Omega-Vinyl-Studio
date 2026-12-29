void communicationTerminal(){
    bool inspect=false;
    {
        cutter::Terminal dialog(profiles.current(),this);
        if(dialog.exec()==QDialog::Accepted){
            auto next=profiles;next.list[next.active]=dialog.settings();
            if(!next.save(profileFile))return warn("Could not save communication settings.");
            profiles=next;displayProfile();
        }
        inspect=dialog.review;
    } // Release the serial port before opening any queue action.
    if(inspect)cuttingManager(this,nullptr,false,false,nullptr,true);
}
