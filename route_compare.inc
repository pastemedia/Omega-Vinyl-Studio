// Included inside namespace cutting. Reorder complete paths only. The engine
// already supplies inner contours before their enclosing artwork.
struct RouteChoice {
    QString name;
    QVector<int> order,bands;
    double travel,reverse,seconds;
    bool blocked;
};

struct RouteOptions {
    QVector<RouteChoice> rows;
    int fastest=-1,leastFeed=-1,groups=0,lettering=-1;
    // Connected sets of overlapping artwork bounds never get interleaved.
    // Retain source order inside a set, including any open or delicate cuts.
    static QVector<QVector<int>> islands(const Plan &plan,QVector<int> &finish){
        QVector<int> root(plan.paths.size());
        std::iota(root.begin(),root.end(),0);
        auto find=[&](int i){
            while(root[i]!=i){root[i]=root[root[i]];i=root[i];}
            return i;
        };
        for(int i=0;i<plan.paths.size();++i){
            if(plan.paths[i].kind!="Art"){finish<<i;continue;}
            for(int j=0;j<i;++j)
                if(plan.paths[j].kind=="Art"&&plan.paths[i].box.intersects(plan.paths[j].box))
                    root[find(i)]=find(j);
        }
        QVector<QVector<int>> sets;
        QVector<int> index(root.size(),-1);
        for(int i=0;i<root.size();++i)if(plan.paths[i].kind=="Art"){
            int id=find(i);
            if(index[id]<0){index[id]=sets.size();sets.append(QVector<int>());}
            sets[index[id]]<<i;
        }
        return sets;
    }
    static QVector<int> grouped(const Plan &plan,const QVector<QVector<int>> &sets,const QVector<int> &finish,bool roll,bool sweep=false){
        QVector<bool> used(sets.size());
        QVector<int> order;
        QPointF last(0,plan.height);
        for(int n=0;n<sets.size();++n){
            int best=-1;double score=std::numeric_limits<double>::infinity();
            for(int i=0;i<sets.size();++i)if(!used[i]){
                const auto &start=plan.paths[sets[i].first()].points.first();
                double cost=QLineF(last,start).length()+ (roll?4*qMax(0.,start.y()-last.y()):0.);
                if(sweep&&best>=0){
                    const auto y=plan.paths[sets[best].first()].points.first().y();
                    if(start.y()<y)continue;
                    if(start.y()>y)score=std::numeric_limits<double>::infinity();
                }
                if(cost<score){best=i;score=cost;}
            }
            used[best]=true;
            order+=sets[best];
            last=plan.paths[order.last()].points.last();
        }
        return order+finish;
    }
    // Reverse runs of whole groups, never the compensated tool paths inside.
    // Entry and exit can differ, so include every changed link in the cost.
    static QVector<int> refine(const Plan &plan,const QVector<QVector<int>> &sets,
                               const QVector<int> &finish,const QVector<int> &seed){
        QVector<int> byPath(plan.paths.size(),-1),sequence;
        for(int i=0;i<sets.size();++i)byPath[sets[i].first()]=i;
        for(int id:seed)if(byPath[id]>=0)sequence<<byPath[id];
        auto link=[&](int a,int b){
            if(b<0&&finish.isEmpty())return 0.;
            auto from=a<0?QPointF(0,plan.height):plan.paths[sets[a].last()].points.last();
            auto to=plan.paths[b<0?finish.first():sets[b].first()].points.first();
            return QLineF(from,to).length();
        };
        for(int pass=0;pass<3;++pass){
            bool changed=false;
            for(int i=0;i+1<sequence.size();++i){
                int prev=i?sequence[i-1]:-1,first=sequence[i],best=i;
                double delta=0,gain=1e-7;
                for(int j=i+1;j<qMin(i+64,sequence.size());++j){
                    int last=sequence[j],before=sequence[j-1],next=sequence.value(j+1,-1);
                    delta+=link(before,last)-link(last,before);
                    double saved=delta+link(prev,first)+link(last,next)-link(prev,last)-link(first,next);
                    if(saved>gain){best=j;gain=saved;}
                }
                if(best>i){
                    std::reverse(sequence.begin()+i,sequence.begin()+best+1);
                    changed=true;
                }
            }
            if(!changed)break;
        }
        QVector<int> order;
        for(int id:sequence)order+=sets[id];
        return order+finish;
    }
    RouteOptions(const Plan &plan,const QVector<int> &bands,int length,int passes,int down,int up,int lift,int turn,double limit){
        if(plan.order.isEmpty()||plan.paths.size()>2000)return;
        Motion initial(plan,passes);
        // Repeat travel, blade motion, turn delays and lifts are order-independent.
        const double fixedTravel=initial.travel-plan.travel(plan.order);
        const double fixedReverse=initial.reverse-plan.rewind(plan.order);
        const double fixedTime=initial.seconds(down,up,lift,turn)-initial.travel/up;
        auto add=[&](QString name,const QVector<int> &order,const QVector<int> &sections=QVector<int>()){
            double travel=fixedTravel+plan.travel(order),reverse=fixedReverse+plan.rewind(order);
            double seconds=fixedTime+travel/up;
            int i=rows.size();
            rows.append(RouteChoice{name,order,sections,travel,reverse,seconds,limit>0&&reverse>limit+1e-7});
            if(rows.last().blocked)return;
            if(fastest<0||seconds<rows[fastest].seconds-1e-7||
               (qAbs(seconds-rows[fastest].seconds)<1e-7&&reverse<rows[fastest].reverse-1e-7))fastest=i;
            if(leastFeed<0||reverse<rows[leastFeed].reverse-1e-7||
               (qAbs(reverse-rows[leastFeed].reverse)<1e-7&&seconds<rows[leastFeed].seconds-1e-7))leastFeed=i;
        };
        add("Current preview",plan.order,bands);
        Plan base=plan;
        std::sort(base.order.begin(),base.order.end());
        add("Source order",base.order);
        Plan shortPath=base,feed=base,section=base;
        shortPath.optimize();feed.optimize(true);
        add("Reduce travel",shortPath.order);
        add("Reduce reverse feed",feed.order);
        QVector<int> finish;
        auto sets=islands(plan,finish);
        for(const auto &set:sets)if(set.size()>1)++groups;
        auto together=grouped(plan,sets,finish,false);
        auto roll=together;
        // A local penalty can send the head down the entire roll before it
        // completes a row. Compare whole routes, including the finishing links.
        for(bool sweep:{false,true}){
            auto next=grouped(plan,sets,finish,true,sweep);
            double change=plan.rewind(next)-plan.rewind(roll);
            if(change<-1e-7||(qAbs(change)<=1e-7&&plan.travel(next)<plan.travel(roll)))roll=next;
        }
        add("Keep details together",together);
        add("Grouped roll feed",roll);
        auto sectionIds=section.bySection(length);
        if(!sectionIds.isEmpty())add(QString("Sections · %1 mm").arg(length),section.order,sectionIds);
        // Prefer the shortest grouped candidate that meets the operator's limit.
        auto smart=together;
        auto eligible=[&](const QVector<int> &v){return limit<=0||fixedReverse+plan.rewind(v)<=limit+1e-7;};
        for(const auto &candidate:{roll,refine(plan,sets,finish,together),refine(plan,sets,finish,roll)}){
            bool ok=eligible(candidate),current=eligible(smart);
            if(ok!=current?ok:plan.travel(candidate)<plan.travel(smart)-1e-7)smart=candidate;
        }
        lettering=rows.size();
        add("Smart lettering",smart);
    }
};

// Auto mode only accepts a grouped improvement with no additional reverse feed.
inline void optimiseDetail(Plan &plan){
    plan.optimize();
    if(plan.paths.size()>2000||plan.order.isEmpty())return;
    QVector<int> finish;
    auto sets=RouteOptions::islands(plan,finish);
    auto seed=RouteOptions::grouped(plan,sets,finish,false);
    auto refined=RouteOptions::refine(plan,sets,finish,seed);
    if(plan.travel(refined)<=plan.travel(plan.order)+1e-7&&plan.rewind(refined)<=plan.rewind(plan.order)+1e-7)
        plan.order=refined;
}

struct RouteDialog:QDialog {
    const RouteOptions &choices;
    QTableWidget table;
    QLabel summary,description;
    QPushButton apply{"Apply selected route"};
    RouteDialog(const RouteOptions &options,double limit,int passes,QWidget *owner):QDialog(owner),choices(options){
        setWindowTitle("Compare cutting routes");resize(955,565);
        auto *body=new QVBoxLayout(this);
        auto *title=new QLabel(QString("CUT ROUTES    /    Passes per path %1    /    %2 overlapping groups    /    Reverse limit %3")
            .arg(passes).arg(options.groups).arg(limit>0?QString::number(limit)+" mm":"off"));
        title->setStyleSheet("background:#19334c;color:white;font-weight:bold;padding:12px;");
        body->addWidget(title);
        auto *tools=new QHBoxLayout;body->addLayout(tools);
        tools->addWidget(new QLabel("Compare with the current preview"));tools->addStretch();
        auto shortcut=[&](QString text,int row){
            auto *button=new QPushButton(text);tools->addWidget(button);
            button->setEnabled(row>=0);button->setAutoDefault(false);
            connect(button,&QPushButton::clicked,this,[this,row]{table.setCurrentCell(row,0);});
        };
        shortcut("Smart lettering",options.lettering);
        shortcut("Fastest estimate",options.fastest);
        shortcut("Least reverse feed",options.leastFeed);
        table.setObjectName("routeTable");
        table.setColumnCount(5);table.setRowCount(options.rows.size());
        table.setHorizontalHeaderLabels({"Route","Travel (mm)","Reverse (mm)","Estimate (s)","Limit check"});
        table.verticalHeader()->hide();table.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table.horizontalHeader()->setSectionResizeMode(0,QHeaderView::Fixed);table.setColumnWidth(0,236);
        table.verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table.setMinimumHeight(270);table.setEditTriggers(QAbstractItemView::NoEditTriggers);
        table.setSelectionMode(QAbstractItemView::SingleSelection);table.setSelectionBehavior(QAbstractItemView::SelectRows);
        table.setAlternatingRowColors(true);
        table.setStyleSheet("QTableWidget{gridline-color:#d3dee6;alternate-background-color:#eff5fa;}QTableWidget::item:selected{background:#087870;color:white;}");
        for(int i=0;i<options.rows.size();++i){
            const auto &r=options.rows[i];
            QStringList values{r.name,QString::number(r.travel,'f',2),QString::number(r.reverse,'f',2),
                QString::number(r.seconds,'f',2),r.blocked?"Blocked":limit>0?"Within limit":"Off"};
            for(int col=0;col<values.size();++col){
                auto *item=new QTableWidgetItem(values[col]);
                item->setTextAlignment((col==0?Qt::AlignLeft:Qt::AlignCenter)|Qt::AlignVCenter);
                if(r.blocked)item->setBackground(QColor("#ffe4dc"));
                table.setItem(i,col,item);
            }
        }
        body->addWidget(&table,1);
        summary.setWordWrap(true);summary.setMinimumHeight(50);body->addWidget(&summary);
        description.setWordWrap(true);description.setMinimumHeight(48);body->addWidget(&description);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Cancel);
        buttons->addButton(&apply,QDialogButtonBox::AcceptRole);apply.setObjectName("applyRoute");
        body->addWidget(buttons);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(&apply,&QPushButton::clicked,this,&QDialog::accept);
        connect(&table,&QTableWidget::currentCellChanged,this,[this](int i){
            if(i<0){apply.setEnabled(false);return;}
            const auto &before=choices.rows.first(),&r=choices.rows[i];
            auto delta=[](double n){return (n>=.005?"+":QString())+QString::number(qAbs(n)<.005?0.:n,'f',2);};
            summary.setStyleSheet(QString("background:%1;color:white;font-weight:bold;padding:9px;").arg(r.blocked?"#983e24":"#146561"));
            summary.setText(QString("%1    /    Travel %2 mm    /    Reverse %3 mm    /    Time %4 s")
                .arg(r.blocked?"BLOCKED":r.name,delta(r.travel-before.travel),delta(r.reverse-before.reverse),delta(r.seconds-before.seconds)));
            description.setText((i==choices.lettering?QString("Groups stay together, inner cuts first. The shortest tested grouped route within the reverse limit is preferred. "):
                i==4||i==5?QString("Overlapping artwork stays together in inside-first order. "):
                i==6?QString("Whole contours are grouped by feed section. No automatic stops. "):QString("Overlapping paths keep their relative order. "))+
                "Blade paths and pass count stay unchanged. Times use the preview rates.");
            apply.setEnabled(i>0&&!r.blocked&&(r.order!=before.order||r.bands!=before.bands));
        });
        table.setCurrentCell(options.fastest<0?0:options.fastest,0);
    }
};
