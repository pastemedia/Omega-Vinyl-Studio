// SetupAPI is available on Windows 7. Enumeration never opens a device or sends a query.
#include <QtCore>
#include <windows.h>
#include <setupapi.h>

namespace cutter {
bool usbDeviceChange(void *message){
    return message&&static_cast<const MSG*>(message)->message==WM_DEVICECHANGE;
}

QMap<QString,QString> presentUsbDevices(QString &error){
    QMap<QString,QString> result;
    HDEVINFO devices=SetupDiGetClassDevsW(nullptr,L"USB",nullptr,DIGCF_ALLCLASSES|DIGCF_PRESENT);
    if(devices==INVALID_HANDLE_VALUE){
        error=QString("USB enumeration failed (Windows error %1).").arg(GetLastError());
        return result;
    }
    SP_DEVINFO_DATA device={};
    device.cbSize=sizeof(device);
    for(DWORD index=0;;++index){
        if(!SetupDiEnumDeviceInfo(devices,index,&device)){
            DWORD code=GetLastError();
            if(code!=ERROR_NO_MORE_ITEMS)error=QString("USB scan incomplete (Windows error %1).").arg(code);
            break;
        }
        wchar_t id[512]={};
        if(!SetupDiGetDeviceInstanceIdW(devices,&device,id,512,nullptr)){
            error=QString("USB scan incomplete (Windows error %1).").arg(GetLastError());
            continue;
        }
        const auto key=QString::fromWCharArray(id);
        if(!key.startsWith("USB\\VID_",Qt::CaseInsensitive))continue;
        auto property=[&](DWORD field){
            wchar_t value[512]={};
            DWORD type=0;
            if(!SetupDiGetDeviceRegistryPropertyW(devices,&device,field,&type,
                    reinterpret_cast<PBYTE>(value),sizeof(value),nullptr)||type!=REG_SZ)return QString();
            value[511]=0;
            return QString::fromWCharArray(value);
        };
        auto label=property(SPDRP_FRIENDLYNAME);
        if(label.isEmpty())label=property(SPDRP_DEVICEDESC);
        // Retain full instance ID only as a local key to distinguish identical bridges.
        result.insert(key,label+"    /    "+key.section(QChar(92),1,1));
    }
    SetupDiDestroyDeviceInfoList(devices);
    return result;
}
}
