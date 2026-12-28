#pragma once
#include "codes.h"
#include <QtPrintSupport/QPrinter>
#include <QtPrintSupport/QPrintDialog>

namespace codes {
inline bool printSymbol(QPrinter &printer,const Symbol &symbol,QString &error){
    double scale=printer.resolution()/25.4;
    QSizeF size=symbol.mm*scale;
    auto sheet=printer.pageRect(QPrinter::DevicePixel);
    if(size.width()>sheet.width()||size.height()>sheet.height()){
        error="The symbol and quiet zones exceed the printable area. Choose larger paper or reduce the size.";return false;
    }
    QPainter p;
    if(!p.begin(&printer)){error="Unable to start the print job.";return false;}
    p.translate((sheet.width()-size.width())/2,(sheet.height()-size.height())/2);
    p.scale(scale,scale);p.fillPath(symbol.path,Qt::black);
    if(!p.end()||printer.printerState()==QPrinter::Error){error="The printer reported an error.";return false;}
    return true;
}
struct Canvas:QWidget {
    Symbol art;
    explicit Canvas(QWidget *parent):QWidget(parent){setMinimumSize(350,300);}
    void paintEvent(QPaintEvent *)override{
        QPainter p(this);p.fillRect(rect(),QColor("#e8eef4"));
        if(art.path.isEmpty()){
            p.setPen(QColor("#506987"));
            p.drawText(rect(),Qt::AlignCenter,"Enter content to preview your code");
            return;
        }
        auto area=rect().adjusted(22,22,-22,-22);
        double k=qMin(area.width()/art.mm.width(),area.height()/art.mm.height());
        QSizeF size=art.mm*k;
        p.translate((width()-size.width())/2,(height()-size.height())/2);
        p.fillRect(QRectF(QPointF(),size),Qt::white);
        p.scale(k,k);p.fillPath(art.path,Qt::black);
    }
};

struct Dialog:QDialog {
    Canvas canvas{this};
    QComboBox kind,security,ecc;
    QLineEdit data,password;
    QCheckBox hidden{"Hidden network"};
    QDoubleSpinBox widthMM,heightMM,threshold;
    QLabel summary,warning,field;
    QLabel destinationLabel{"Encoded destination"};
    QPlainTextEdit destination;
    QPushButton svg{"Save SVG..."},pdf{"Save PDF..."},print{"Print..."};
    QDialogButtonBox buttons{QDialogButtonBox::Ok|QDialogButtonBox::Cancel};
    void refresh(){
        Settings s;
        s.kind=Kind(kind.currentIndex());s.data=data.text();s.password=password.text();
        s.security=security.currentData().toString();s.hidden=hidden.isChecked();
        s.width=widthMM.value();s.height=heightMM.value();s.ecc=ecc.currentIndex();
        canvas.art=generate(s);canvas.update();
        auto &a=canvas.art;
        bool valid=a.error.isEmpty()&&!a.path.isEmpty();
        // Show the normalised URL independently of the scrolled input.
        // Never echo credentials or personal QR data into this panel.
        bool website=valid&&s.kind==Website;
        destinationLabel.setVisible(website);destination.setVisible(website);
        destination.setPlainText(website?payload(s):QString());
        for(auto *b:{&svg,&pdf,&print})b->setEnabled(valid);
        buttons.button(QDialogButtonBox::Ok)->setEnabled(valid&&a.pitch>=.1);
        bool smallModule=a.pitch<threshold.value();
        summary.setText(valid?a.caption+QString("\nModule %1 mm    /    Quiet zone L %2 mm   R %3 mm")
            .arg(a.pitch,0,'f',3).arg(a.left*a.pitch,0,'f',2).arg(a.right*a.pitch,0,'f',2):"Waiting for valid data");
        warning.setStyleSheet(!valid||smallModule?"background:#fff0d8;color:#814313;padding:8px;":
            "background:#dbf3ed;color:#085a50;padding:8px;");
        warning.setText(!valid?a.error:a.pitch<.1?"Below 0.1 mm per module. Enlarge before inserting for cutting.":
                        smallModule?QString("Fine cuts. Increase width to at least %1 mm for your minimum module size.")
                        .arg(std::ceil(s.width/a.pitch*threshold.value()*100)/100,0,'f',2):
                        "Keep the white margins clear. Scan a test at actual size before production.");
    }
    void save(exporting::Format format){
        QString ext=exporting::extensions().at(format);
        QFileDialog dialog(this,"Save symbol",QString(),ext.toUpper()+" (*."+ext+")");
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setDefaultSuffix(ext);dialog.selectFile("symbol."+ext);
        if(dialog.exec()!=QDialog::Accepted||dialog.selectedFiles().isEmpty())return;
        auto name=dialog.selectedFiles().first();
        try{exporting::writeFile(name,canvas.art.page(),format,300);}
        catch(const QString &message){QMessageBox::warning(this,"Export",message);}
    }
    explicit Dialog(QWidget *parent):QDialog(parent){
        setWindowTitle("QR Code and Barcode Studio");resize(912,605);
        setStyleSheet("QPushButton:disabled{color:#889bad;background:#edf1f6;}"
                      "QPushButton#insert:enabled{background:#007971;color:white;border-color:#00635a;}");
        auto *layout=new QVBoxLayout(this);
        auto *body=new QHBoxLayout;layout->addLayout(body,1);
        auto *left=new QVBoxLayout;body->addLayout(left,1);
        left->addWidget(&canvas,1);
        summary.setStyleSheet("background:#193852;color:white;padding:10px;");summary.setAlignment(Qt::AlignCenter);
        summary.setMinimumHeight(2*fontMetrics().height()+24);left->addWidget(&summary);
        auto *panel=new QWidget;panel->setFixedWidth(325);body->addWidget(panel);
        auto *side=new QVBoxLayout(panel);side->setContentsMargins(8,0,0,0);
        auto title=[side](QString s){
            auto *label=new QLabel(s);label->setStyleSheet("color:#315373;font-weight:bold;padding:5px 0;");side->addWidget(label);
        };
        title("SYMBOL");
        kind.addItems({"QR  /  Text","QR  /  Website","QR  /  Phone","QR  /  Email","QR  /  Wi-Fi","Code 128 B","EAN-13"});
        side->addWidget(&kind);side->addWidget(&field);side->addWidget(&data);
        auto *network=new QWidget;
        auto *wifi=new QFormLayout(network);wifi->setContentsMargins(0,0,0,0);
        security.addItem("WPA / WPA2","WPA");security.addItem("WEP","WEP");security.addItem("Open","nopass");
        password.setEchoMode(QLineEdit::Password);password.setMaxLength(256);
        wifi->addRow("Security",&security);wifi->addRow("Password",&password);wifi->addRow(&hidden);
        auto *privacy=new QLabel("Anyone who scans the code can read the network credentials.");
        privacy->setWordWrap(true);wifi->addRow(privacy);side->addWidget(network);
        title("PHYSICAL SIZE");
        auto *form=new QFormLayout;side->addLayout(form);
        for(auto *box:{&widthMM,&heightMM,&threshold}){
            box->setSuffix(" mm");box->setRange(1,5000);box->setKeyboardTracking(false);
        }
        widthMM.setValue(80);heightMM.setValue(30);
        threshold.setRange(.1,10);threshold.setSingleStep(.1);threshold.setValue(.5);
        form->addRow("Overall width",&widthMM);
        auto *heightLabel=new QLabel("Bar height");form->addRow(heightLabel,&heightMM);
        ecc.addItems({"Low  /  L","Medium  /  M","Quartile  /  Q","High  /  H"});ecc.setCurrentIndex(1);
        auto *level=new QLabel("QR correction");form->addRow(level,&ecc);
        form->addRow("Cut warning below",&threshold);
        auto *help=new QLabel("Width includes quiet zones. QR codes are square. Print uses actual size. Only black shapes become cut paths.");
        help->setWordWrap(true);side->addWidget(help);
        destination.setReadOnly(true);destination.setWordWrapMode(QTextOption::WrapAnywhere);
        destination.setFixedHeight(3*fontMetrics().height()+16);
        destination.setStyleSheet("background:#e6f2f7;color:#154867;border:0;padding:3px;");
        side->addWidget(&destinationLabel);side->addWidget(&destination);side->addStretch();
        layout->addWidget(&warning);
        auto *footer=new QHBoxLayout;layout->addLayout(footer);
        for(auto *b:{&svg,&pdf,&print}){b->setAutoDefault(false);footer->addWidget(b);}
        footer->addStretch();footer->addWidget(&buttons);
        auto *ok=buttons.button(QDialogButtonBox::Ok);ok->setText("Insert vectors");ok->setObjectName("insert");
        connect(&buttons,&QDialogButtonBox::accepted,this,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&svg,&QPushButton::clicked,this,[this]{save(exporting::Svg);});
        connect(&pdf,&QPushButton::clicked,this,[this]{save(exporting::Pdf);});
        connect(&print,&QPushButton::clicked,this,[this]{
            QPrinter printer(QPrinter::HighResolution);
            QPrintDialog dialog(&printer,this);
            if(dialog.exec()!=QDialog::Accepted)return;
            QString error;
            if(!printSymbol(printer,canvas.art,error))QMessageBox::warning(this,"Print",error);
        });
        auto change=[this,network,heightLabel,level](int i){
            bool qr=i<Code128;
            network->setVisible(i==Wifi);
            if(i!=Wifi)password.clear();
            field.setText(QStringList{"Text","Website address","Phone number","Email address","Network name (SSID)","Printable ASCII","12 or 13 digits"}.at(i));
            data.setPlaceholderText(QStringList{"Enter text","https://example.org","+91 1234567890","name@example.org","Network name","Item number","Check digit calculated"}.at(i));
            heightLabel->setVisible(!qr);heightMM.setVisible(!qr);
            level->setVisible(qr);ecc.setVisible(qr);
            refresh();
        };
        connect(&kind,QOverload<int>::of(&QComboBox::currentIndexChanged),this,change);
        for(auto *input:{&data,&password})connect(input,&QLineEdit::textChanged,this,[this]{refresh();});
        connect(&security,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this](int i){
            password.setEnabled(i!=2);if(i==2)password.clear();refresh();
        });
        connect(&hidden,&QCheckBox::toggled,this,[this]{refresh();});
        connect(&ecc,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{refresh();});
        for(auto *box:{&widthMM,&heightMM,&threshold})
            connect(box,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{refresh();});
        change(0);data.setFocus();
    }
};
}
