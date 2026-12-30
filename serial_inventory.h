#pragma once
#include "cutter.h"

namespace cutter {
struct SerialPortEntry {
    QString identity,description;
    bool operator==(const SerialPortEntry &other)const{
        return identity==other.identity&&description==other.description;
    }
};
using SerialInventory=QMap<QString,SerialPortEntry>;
inline SerialInventory serialInventory(){
    SerialInventory found;
    for(const auto &info:QSerialPortInfo::availablePorts()){
        auto desc=info.systemLocation()+"   "+info.description()+"   "+info.manufacturer();
        if(info.hasVendorIdentifier()&&info.hasProductIdentifier()){
            desc+=QString("\nUSB VID %1   PID %2").arg(info.vendorIdentifier(),4,16,QChar('0')).arg(info.productIdentifier(),4,16,QChar('0')).toUpper();
            const auto family=bridgeHint(info.vendorIdentifier(),info.productIdentifier());
            if(!family.isEmpty())desc+="   /   "+family;
        }
        if(!info.serialNumber().isEmpty())desc+="   S/N "+info.serialNumber();
        found.insert(info.portName(),{adapterId(info),desc});
    }
    return found;
}
struct PortMatch {
    QString port,state,advice;
    bool moved=false,blocked=false;
};
inline PortMatch matchPort(const Profile &p,const SerialInventory &ports){
    if(p.serialPending)
        return {{},"Serial inactive","USB serial is inactive. Use LAN / UDisk, or configure serial in Connection wizard."};
    if(p.adapter.isEmpty()){
        if(p.port.isEmpty())return {{},"Unassigned","Choose a port and match its settings to the cutter panel."};
        if(!ports.contains(p.port))return {{},"Offline","No USB binding. Verify the port in Device Manager before selecting a replacement."};
        return {p.port,"Unbound","Port name only. Confirm the cutter and consider binding a unique serial number."};
    }
    QString found;
    for(auto it=ports.cbegin();it!=ports.cend();++it)if(it->identity==p.adapter){
        if(!found.isEmpty())return {{},"Ambiguous","Duplicate USB identity. Disconnect the extra idle adapter and refresh.",false,true};
        found=it.key();
    }
    if(found.isEmpty())return {{},ports.contains(p.port)?"Wrong adapter":"Missing",
        "Saved USB identity unavailable. Check the cable and driver. No replacement selected.",false,true};
    if(found!=p.port)return {found,"Port changed","Unique USB match. Verify the attached cutter, then test the new port before saving.",true};
    return {found,"Matched","USB adapter matched. Confirm the cutter attached to this bridge."};
}
}
