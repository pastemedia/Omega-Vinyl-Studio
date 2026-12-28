void advanceAfterCut(const spool::Job &job){
    QDialog dialog(this);dialog.setWindowTitle("Advance vinyl   /   Tool up");
    QVBoxLayout layout(&dialog);
    QLabel instruction("Check the cut is finished and the machine is idle. Remove the tool. Verify the last position and unchanged origin. This moves to an absolute feed position, keeping X fixed.");
    instruction.setWordWrap(true);instruction.setFixedWidth(460);layout.addWidget(&instruction);
    QDoubleSpinBox extra;extra.setRange(0.1,500);extra.setPrefix("Beyond the furthest cut   ");extra.setSuffix(" mm");extra.setValue(10);
    layout.addWidget(&extra);
    QLabel detail;detail.setTextFormat(Qt::PlainText);detail.setWordWrap(true);
    detail.setStyleSheet("background:#e2f1ef;color:#125954;padding:10px;");layout.addWidget(&detail);
    QDialogButtonBox buttons(QDialogButtonBox::Cancel);
    auto *go=buttons.addButton("Review advance...",QDialogButtonBox::AcceptRole);
    layout.addWidget(&buttons);
    auto update=[&]{
        consoleui::Advance move(job,extra.value());
        go->setEnabled(!move.bytes.isEmpty());
        detail.setText(move.bytes.isEmpty()?QString("Outside the loaded length. Reduce the extra feed."):
            QString("X %1 mm    /    Y %2 → %3 mm\n%4").arg(move.x,0,'f',3).arg(move.endY,0,'f',3)
            .arg(move.targetY,0,'f',3).arg(QString::fromLatin1(move.bytes)));
    };
    connect(&extra,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,update);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    update();
    if(dialog.exec()!=QDialog::Accepted)return;
    consoleui::Advance move(job,extra.value());
    if(!move.bytes.isEmpty())transmit(move.bytes,job.profile,false,1,nullptr,0,false,
        QString("Advance vinyl to X %1, Y %2 mm").arg(move.x,0,'f',3).arg(move.targetY,0,'f',3),false,true);
}
