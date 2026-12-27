#pragma once
#include "production.h"

namespace production {
inline void numeric(QDoubleSpinBox &spin,double hi,QString suffix=QString()){
    spin.setRange(0,hi);spin.setDecimals(2);spin.setSuffix(suffix);spin.setKeyboardTracking(false);
}
inline Money hundred(const QDoubleSpinBox &spin){return qRound64(spin.value()*100);}
inline void formButtons(QDialog &dlg,QFormLayout &form){
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
    form.addRow(buttons);
}
struct Pricing:QDialog {
    QLineEdit title,seller,contact;
    QComboBox buyer,roll,method;
    QDoubleSpinBox width,length,labour,other,rate;
    QLabel summary,stock;
    Source source;
    explicit Pricing(Store &store,Source input,QWidget *owner):QDialog(owner),source(input){
        setWindowTitle("New quotation   /   INR");resize(590,688);
        auto *layout=new QVBoxLayout(this);
        auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);
        auto *panel=new QWidget;scroll->setWidget(panel);layout->addWidget(scroll);
        auto *form=new QFormLayout(panel);
        for(auto *combo:{&buyer,&roll}){
            combo->setMinimumContentsLength(12);
            combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        }
        auto customers=store.query("SELECT id,name,phone FROM customers ORDER BY name");
        while(customers.next())buyer.addItem(customers.value(1).toString()+"   "+customers.value(2).toString(),customers.value(0));
        auto rolls=store.query("SELECT id,name,width,remaining,purchase FROM rolls ORDER BY name");
        while(rolls.next()){
            roll.addItem(rolls.value(1).toString()+"   /   "+mm(rolls.value(2).toLongLong())+" mm",rolls.value(0));
            for(int i=2;i<=4;i++)roll.setItemData(roll.count()-1,rolls.value(i),Qt::UserRole+i);
        }
        auto last=store.query("SELECT seller,contact FROM jobs ORDER BY id DESC LIMIT 1");
        if(last.next()){seller.setText(last.value(0).toString());contact.setText(last.value(1).toString());}
        seller.setMaxLength(65);contact.setMaxLength(100);title.setMaxLength(90);title.setText(source.title);
        form->addRow("Business",&seller);form->addRow("Business contact",&contact);
        form->addRow("Customer",&buyer);form->addRow("Job description",&title);form->addRow("Roll",&roll);
        numeric(width,50000," mm");numeric(length,1000000," mm");
        width.setValue(source.width);length.setValue(source.length);
        if(!source.plot.isEmpty()){width.setMinimum(source.width);length.setMinimum(source.length);}
        form->addRow("Billable width",&width);form->addRow("Total feed incl. copies",&length);
        stock.setWordWrap(true);form->addRow(&stock);
        numeric(labour,10000000," INR");numeric(other,10000000," INR");
        form->addRow("Labour cost",&labour);form->addRow("Other costs",&other);
        method.addItems(methods());form->addRow("Sell by",&method);
        numeric(rate,1000000," INR");form->addRow("Rate / target margin",&rate);
        summary.setStyleSheet("background:#16334a;color:white;padding:14px;font-weight:bold;");
        summary.setWordWrap(true);summary.setMinimumHeight(110);layout->addWidget(&summary);
        auto *note=new QLabel("Rates per foot set the whole sale price. Target margin includes material, labour and other costs. Tax is excluded.");
        note->setWordWrap(true);layout->addWidget(note);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);
        connect(buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        layout->addWidget(buttons);
        for(auto *box:{&width,&length,&labour,&other,&rate})
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{updatePrice();});
        connect(&roll,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{updatePrice();});
        connect(&method,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int i){
            rate.setValue(0);rate.setMaximum(i==2?99.99:1000000);
            rate.setSuffix(i==2?" %":" INR");updatePrice();
        });
        updatePrice();
    }
    Job job() const{
        Job j;j.seller=seller.text();j.contact=contact.text();j.title=title.text();
        j.customer=buyer.currentData().toInt();j.roll=roll.currentData().toInt();
        j.width=hundred(width);j.length=hundred(length);
        j.labour=hundred(labour);j.other=hundred(other);j.method=method.currentIndex();j.rate=hundred(rate);
        j.plot=source.plot;j.project=source.project;return j;
    }
    void updatePrice(){
        auto j=job();
        auto left=roll.currentData(Qt::UserRole+3).toLongLong();
        auto purchase=roll.currentData(Qt::UserRole+4).toLongLong();
        stock.setText(QString("%1 mm available   /   %2 per metre%3").arg(mm(left),inr(purchase),
            j.length>left?"   /   Short stock":""));
        try{
            if(j.width>roll.currentData(Qt::UserRole+2).toLongLong())throw QString("Choose a wider roll.");
            auto e=estimate(j.width,j.length,purchase,j.labour,j.other,j.method,j.rate);
            summary.setText(QString("%1 sq ft    /    %2 running ft\nMaterial %3    /    Total cost %4\nQuote %5    /    Profit %6    /    %7% margin")
                .arg(j.width/30480.*(j.length/30480.),0,'f',3).arg(j.length/30480.,0,'f',3)
                .arg(inr(e.material),inr(e.cost),inr(e.price),inr(e.profit())).arg(e.margin(),0,'f',2));
        }catch(const QString &e){summary.setText(e);}
    }
};

struct Manager:QDialog {
    Store &store;
    Source source;
    QTabWidget tabs;
    QTableWidget jobs,customers,stock,history,report;
    QDateEdit start,end;
    QLabel totals;
    QComboBox filter;
    QLineEdit find;
    explicit Manager(Store &db,Source initial,QWidget *parent):QDialog(parent),store(db),source(initial){
        setWindowTitle("Production   /   Omega Vinyl Studio");resize(1100,635);
        auto *layout=new QVBoxLayout(this);
        auto *heading=new QLabel("  OMEGA   /   PRODUCTION     /     Local workspace");
        heading->setStyleSheet("background:#16334a;color:white;padding:12px;font-weight:bold;");
        layout->addWidget(heading);layout->addWidget(&tabs);
        auto page=[&](QString name,QTableWidget &table,QStringList columns){
            auto *panel=new QWidget;auto *v=new QVBoxLayout(panel);auto *row=new QHBoxLayout;
            v->addLayout(row);v->addWidget(&table);tabs.addTab(panel,name);
            table.setColumnCount(columns.size());table.setHorizontalHeaderLabels(columns);
            table.setEditTriggers(QAbstractItemView::NoEditTriggers);
            table.setSelectionBehavior(QAbstractItemView::SelectRows);
            table.setSelectionMode(QAbstractItemView::SingleSelection);
            table.setAlternatingRowColors(true);table.verticalHeader()->hide();
            table.horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
            table.horizontalHeader()->setStretchLastSection(true);
            return row;
        };
        auto button=[this](QHBoxLayout *row,QString text,auto fn){
            auto *b=new QPushButton(text);b->setAutoDefault(false);row->addWidget(b);
            connect(b,&QPushButton::clicked,this,[this,fn]{
                try{fn();}catch(const QString &error){QMessageBox::warning(this,"Production",error);}
            });
            return b;
        };
        auto *queue=page("Job queue",jobs,{"ID","Stage","Customer","Job","Roll","Feed mm","Quote","Created"});
        filter.addItems({"Active","All jobs","Completed","Cancelled"});queue->addWidget(&filter);
        button(queue,"New quote",[this]{create();})->setStyleSheet("background:#087870;color:white;padding:7px;");
        button(queue,"Quotation PDF",[this]{quote();});
        button(queue,"Advance stage",[this]{advance(false);});
        button(queue,"Cancel job",[this]{advance(true);});
        button(queue,"Save project",[this]{attachment(false);});
        button(queue,"Save PLT",[this]{attachment(true);});
        connect(&filter,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{safeRefresh();});
        auto *people=page("Customers",customers,{"ID","Customer","Phone / email","Address"});
        find.setPlaceholderText("Find a customer or contact");people->addWidget(&find);
        connect(&find,&QLineEdit::textChanged,this,[this]{search();});
        button(people,"Add customer",[this]{person(0);});
        button(people,"Edit customer",[this]{person(selected(customers));});
        auto *inventory=page("Vinyl rolls",stock,{"ID","Material / colour","Width mm","Remaining mm","Cost / m","Queued + running mm","Available after queue mm"});
        button(inventory,"Add roll",[this]{addRoll();});
        button(inventory,"Adjust balance",[this]{adjust();});inventory->addStretch();
        page("History",history,{"Event","Time","Job","Roll","Change mm","Activity"});
        auto *reports=page("Reports",report,{"ID","Completed","Customer","Job","Roll","Feed mm","Cost","Quoted","Profit"});
        start.setDate(QDate::currentDate().addMonths(-1));end.setDate(QDate::currentDate());
        for(auto *date:{&start,&end}){date->setCalendarPopup(true);date->setDisplayFormat("dd MMM yyyy");reports->addWidget(date);}
        button(reports,"Run report",[this]{reportRows();});
        button(reports,"Export CSV",[this]{exportReport();});
        totals.setStyleSheet("background:#e0f2ef;color:#135d5a;padding:11px;font-weight:bold;");
        reports->addWidget(&totals,1);
        auto *bottom=new QHBoxLayout;layout->addLayout(bottom);
        auto *summary=new QLabel(source.title.isEmpty()?"Manual queue. Stock changes on completion only.":"New quote source: "+source.title);
        summary->setTextFormat(Qt::PlainText);bottom->addWidget(summary,1);
        button(bottom,"Refresh",[this]{refresh();});button(bottom,"Close",[this]{reject();});
        refresh();
    }
    static int selected(QTableWidget &t){
        int row=t.currentRow();if(row<0||t.isRowHidden(row))throw QString("Select a row first.");
        return t.item(row,0)->text().toInt();
    }
    static void append(QTableWidget &table,QStringList cells){
        int row=table.rowCount();table.insertRow(row);
        for(int i=0;i<cells.size();i++)table.setItem(row,i,new QTableWidgetItem(cells[i]));
    }
    void search(){
        for(int i=0;i<customers.rowCount();i++){
            auto s=customers.item(i,1)->text()+" "+customers.item(i,2)->text();
            customers.setRowHidden(i,!s.contains(find.text(),Qt::CaseInsensitive));
        }
    }
    void safeRefresh(){try{refresh();}catch(const QString &e){QMessageBox::warning(this,"Production",e);}}
    void refresh(){
        for(auto *t:{&jobs,&customers,&stock,&history})t->setRowCount(0);
        auto q=store.query("SELECT id,stage,buyer,title,stock,length,price,created FROM jobs ORDER BY CASE stage WHEN 2 THEN 0 WHEN 1 THEN 1 WHEN 0 THEN 2 ELSE 3 END,id");
        while(q.next()){
            int stage=q.value(1).toInt(),f=filter.currentIndex();
            if((f==0&&stage>=Completed)||(f>=2&&stage!=f+1))continue;
            append(jobs,{q.value(0).toString(),stages().at(stage),q.value(2).toString(),q.value(3).toString(),
                         q.value(4).toString(),mm(q.value(5).toLongLong()),inr(q.value(6).toLongLong()),q.value(7).toString()});
        }
        q=store.query("SELECT id,name,phone,address FROM customers ORDER BY name");
        while(q.next())append(customers,{q.value(0).toString(),q.value(1).toString(),q.value(2).toString(),q.value(3).toString()});
        search();
        q=store.query("SELECT r.id,r.name,r.width,r.remaining,r.purchase,COALESCE(sum(j.length),0) FROM rolls r "
                      "LEFT JOIN jobs j ON r.id=j.roll AND j.stage IN (1,2) GROUP BY r.id ORDER BY r.name");
        while(q.next()){
            auto left=q.value(3).toLongLong(),planned=q.value(5).toLongLong();
            append(stock,{q.value(0).toString(),q.value(1).toString(),mm(q.value(2).toLongLong()),mm(left),inr(q.value(4).toLongLong()),mm(planned),mm(left-planned)});
            if(planned>left)stock.item(stock.rowCount()-1,6)->setForeground(QColor("#b22d21"));
        }
        q=store.query("SELECT e.id,e.stamp,e.job,r.name,e.change,e.detail FROM events e JOIN rolls r ON r.id=e.roll ORDER BY e.id DESC");
        while(q.next())append(history,{q.value(0).toString(),q.value(1).toString(),q.value(2).toString(),q.value(3).toString(),mm(q.value(4).toLongLong()),q.value(5).toString()});
        reportRows();
    }
    void person(int id){
        QDialog dlg(this);dlg.setWindowTitle("Customer");dlg.resize(460,200);QFormLayout form(&dlg);
        QLineEdit name,phone,address;
        name.setMaxLength(75);phone.setMaxLength(50);address.setMaxLength(110);
        if(id){
            auto r=store.one("SELECT name,phone,address FROM customers WHERE id=?",{id});
            name.setText(r.value(0).toString());phone.setText(r.value(1).toString());address.setText(r.value(2).toString());
        }
        form.addRow("Name",&name);form.addRow("Phone / email",&phone);form.addRow("Address",&address);formButtons(dlg,form);
        if(dlg.exec()!=Accepted)return;
        store.customer(name.text(),phone.text(),address.text(),id);refresh();
    }
    void addRoll(){
        QDialog dlg(this);dlg.setWindowTitle("Vinyl roll");dlg.resize(440,230);QFormLayout form(&dlg);
        QLineEdit name;name.setMaxLength(70);QDoubleSpinBox width,length,cost;
        numeric(width,50000," mm");width.setValue(source.width);numeric(length,1000000," mm");numeric(cost,1000000," INR");
        form.addRow("Roll / colour",&name);form.addRow("Width",&width);form.addRow("Opening length",&length);form.addRow("Cost per metre",&cost);formButtons(dlg,form);
        if(dlg.exec()!=Accepted)return;
        store.roll(name.text(),hundred(width),hundred(length),hundred(cost));refresh();
    }
    void adjust(){
        int id=selected(stock);
        QDialog dlg(this);dlg.setWindowTitle("Adjust stock");QFormLayout form(&dlg);
        QDoubleSpinBox change;numeric(change,1000000," mm");change.setMinimum(-1000000);
        QLineEdit reason;reason.setMaxLength(120);form.addRow("Add (+) or remove (-)",&change);form.addRow("Reason",&reason);formButtons(dlg,form);
        if(dlg.exec()!=Accepted)return;
        store.adjust(id,hundred(change),reason.text());refresh();
    }
    void create(){
        if(!customers.rowCount()){tabs.setCurrentIndex(1);person(0);if(!customers.rowCount())return;}
        if(!stock.rowCount()){tabs.setCurrentIndex(2);addRoll();if(!stock.rowCount())return;}
        tabs.setCurrentIndex(0);
        Pricing dlg(store,source,this);
        int id=0;
        while(!id&&dlg.exec()==Accepted){
            try{
                auto job=dlg.job();
                auto p=store.one("SELECT purchase FROM rolls WHERE id=?",{job.roll}).value(0).toLongLong();
                if(estimate(job.width,job.length,p,job.labour,job.other,job.method,job.rate).profit()<0&&
                   QMessageBox::question(this,"Below cost","Save this loss-making quotation?",QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)continue;
                id=store.create(job);
            }catch(const QString &e){QMessageBox::warning(this,"Quote",e);}
        }
        if(!id)return;
        filter.setCurrentIndex(0);refresh();
        for(int i=0;i<jobs.rowCount();i++)if(jobs.item(i,0)->text().toInt()==id)jobs.selectRow(i);
    }
    void advance(bool cancel){
        int id=selected(jobs);
        int from=stages().indexOf(jobs.item(jobs.currentRow(),1)->text());
        if(from>=Completed)throw QString("This job is closed.");
        int to=cancel?Cancelled:from+1;
        QString question=QString("Move job %1 to %2?").arg(id).arg(stages().at(to));
        if(to==Completed)question+="\nThis deducts "+jobs.item(jobs.currentRow(),5)->text()+" mm from inventory.";
        if(QMessageBox::question(this,"Job stage",question,QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        store.transition(id,from,to);refresh();
    }
    void quote(){
        int id=selected(jobs);
        auto row=store.one("SELECT * FROM jobs WHERE id=?",{id});
        auto name=QFileDialog::getSaveFileName(this,"Save quotation",QString("Q-%1.pdf").arg(id),"PDF (*.pdf)");
        if(!name.isEmpty()&&!quotation(row,name))throw QString("Could not write quotation PDF.");
    }
    void attachment(bool plot){
        int id=selected(jobs);
        auto data=store.one(plot?"SELECT plot FROM jobs WHERE id=?":"SELECT project FROM jobs WHERE id=?",{id}).value(0).toByteArray();
        if(data.isEmpty())throw QString("No attachment. Create the job from the cut preview to capture a PLT.");
        auto name=QFileDialog::getSaveFileName(this,"Save job attachment",QString("job-%1").arg(id)+(plot?".plt":".cutproj"));
        if(name.isEmpty())return;
        QSaveFile file(name);
        if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit())throw QString("Cannot save attachment.");
    }
    void reportRows(){
        report.setRowCount(0);totals.clear();
        if(start.date()>end.date()){totals.setText("Check date range");return;}
        auto q=store.completed(start.date().toString(Qt::ISODate),end.date().addDays(1).toString(Qt::ISODate));
        Money cost=0,price=0;qint64 feed=0;
        while(q.next()){
            cost+=q.value(6).toLongLong();price+=q.value(7).toLongLong();feed+=q.value(5).toLongLong();
            append(report,{q.value(0).toString(),q.value(1).toString(),q.value(2).toString(),q.value(3).toString(),q.value(4).toString(),
                mm(q.value(5).toLongLong()),amount(q.value(6).toLongLong()),amount(q.value(7).toLongLong()),amount(q.value(8).toLongLong())});
        }
        totals.setText(QString("%1 jobs  /  %2 m  /  Cost %3  /  Quoted %4  /  Profit %5").arg(report.rowCount())
            .arg(feed/100000.,0,'f',3).arg(inr(cost),inr(price),inr(price-cost)));
    }
    void exportReport(){
        reportRows();if(!report.rowCount())throw QString("No completed jobs for these dates.");
        QString name=QFileDialog::getSaveFileName(this,"Production report","completed.csv","CSV (*.csv)");
        if(name.isEmpty())return;
        QByteArray bytes("\xef\xbb\xbf");
        for(int i=-1;i<report.rowCount();i++){
            QStringList fields;
            for(int j=0;j<report.columnCount();j++){
                QString cell=(i<0?report.horizontalHeaderItem(j):report.item(i,j))->text();
                if(j>=2&&j<=4&&cell.contains(QRegularExpression("^\\s*[=+@-]")))cell.prepend("'");
                fields<<("\""+cell.replace("\"","\"\"")+"\"");
            }
            bytes+=fields.join(",").toUtf8()+"\r\n";
        }
        QSaveFile file(name);
        if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())throw QString("Cannot save report.");
    }
};
} // namespace production
