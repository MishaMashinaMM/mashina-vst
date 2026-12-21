/* SPDX-License-Identifier: GPL-3.0-only */
#include "DistrhoUI.hpp"
#include "Window.hpp"
#include "Panel.hpp"
#include "state_format.h"
#include <vector>
#include <string>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

START_NAMESPACE_DISTRHO
PanelBridge* getMashinaPanel(void* instance);
bool mashinaExportMsb(void*,std::vector<uint8_t>&);
bool mashinaImportMsb(void*,const uint8_t*,uint32_t);

namespace {
constexpr int W=704,H=470;
constexpr COLORREF bg=RGB(16,17,20), orange=RGB(242,66,12), fg=RGB(233,231,225);
const char* buttonNames[]={"FX","SEL","ENV","LFO","EDIT","GLO","HOME","SAVE","ARP","SEQ","PLAY","REC","OCT-","OCT+"};
const char* encoderNames[]={"SELECT","ALGO","PRESET","K1","K2","K3","K4","MASTER"};
const int whiteKeys[]={0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26};
const char* noteNames[]={"F","F#","G","G#","A","A#","B","C","C#","D","D#","E"};
RECT box(int x,int y,int w,int h){return RECT{x,y,x+w,y+h};}
RECT importRect(){return box(430,12,125,31);}
RECT exportRect(){return box(561,12,125,31);}
bool chooseMsb(HWND owner,bool save,wchar_t (&path)[32768]) {
    OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=owner;
    of.lpstrFilter=L"MASHINA SAMPLER backup (*.MSB)\0*.MSB\0All files\0*.*\0\0";
    of.lpstrFile=path;of.nMaxFile=32768;of.lpstrDefExt=L"MSB";
    of.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|
             (save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    return save?GetSaveFileNameW(&of)!=FALSE:GetOpenFileNameW(&of)!=FALSE;
}
bool readMsb(const wchar_t* path,std::vector<uint8_t>& data) {
    HANDLE h=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER size{};
    bool ok=GetFileSizeEx(h,&size) && size.QuadPart>=MASHINA_MSB_MIN && size.QuadPart<=MASHINA_MSB_MAX;
    if(ok) {
        try {data.resize(static_cast<size_t>(size.QuadPart));}
        catch(...){CloseHandle(h);return false;}
        DWORD got=0;
        ok=ReadFile(h,data.data(),DWORD(data.size()),&got,nullptr) && got==data.size();
    }
    CloseHandle(h);return ok;
}
bool writeMsb(const wchar_t* path,const std::vector<uint8_t>& data) {
    // Never truncate an existing good backup if writing the new file fails.
    std::wstring temp=std::wstring(path)+L".tmp-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount());
    HANDLE h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD wrote=0;
    bool ok=WriteFile(h,data.data(),DWORD(data.size()),&wrote,nullptr) && wrote==data.size() && FlushFileBuffers(h);
    CloseHandle(h);
    if(ok)ok=MoveFileExW(temp.c_str(),path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
    if(!ok)DeleteFileW(temp.c_str());
    return ok;
}
RECT buttonRect(int i) {
    if(i>=12)return box(430+(i-12)*124,258,116,31);
    return box(430+(i%3)*86,58+(i/3)*36,80,30);
}
RECT knobRect(int i) {
    if(i<3)return box(16,79+i*72,94,64);
    if(i<7)return box(16+(i-3)*102,321,94,54);
    return box(430,298,252,76);
}
RECT whiteRect(int i){return box(16+i*42,385,41,66);}
RECT blackRect(int i){return box(16+(i+1)*42-13,385,25,39);}
void fill(HDC dc,RECT r,COLORREF color){HBRUSH b=CreateSolidBrush(color);FillRect(dc,&r,b);DeleteObject(b);}
void label(HDC dc,RECT r,const char* s,COLORREF color=fg,UINT align=DT_CENTER) {
    SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);
    DrawTextA(dc,s,-1,&r,align|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);
}
bool hit(RECT r,POINT p){return PtInRect(&r,p)!=FALSE;}
}
class MashinaUI final : public UI {
    PanelBridge* bridge;
    HWND window=nullptr;
    WNDPROC previous=nullptr;
    HFONT font=nullptr, titleFont=nullptr;
    PanelFrame frame;
    uint32_t rgb[240*240]{};
    uint32_t latched=0, momentary=0, keyMask=0;
    int drag=-1,lastY=0,carry=0,master=700;
    unsigned generation=0;
    static LRESULT CALLBACK route(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
        auto* self=reinterpret_cast<MashinaUI*>(GetWindowLongPtr(hwnd,GWLP_USERDATA));
        return self?self->message(hwnd,msg,w,l):DefWindowProc(hwnd,msg,w,l);
    }
    void action(uint32_t type,uint32_t role,int32_t value) {
        if(bridge && !bridge->send({type,role,value})) {
            momentary=latched=keyMask=0;drag=-1;
        }
    }
    void buttons(){action(PanelButtons,0,static_cast<int32_t>(latched|momentary));}
    void keys(){action(PanelKeys,0,static_cast<int32_t>(keyMask));}
    void release() {
        if(momentary){momentary=0;buttons();}
        if(keyMask){keyMask=0;keys();}
        drag=-1;carry=0;
    }
    void releaseAll() {release();if(latched){latched=0;buttons();}}
    void transfer(bool save) {
        releaseAll();
        wchar_t path[32768]={};
        if(!chooseMsb(window,save,path))return;
        if(!save && MessageBoxW(window,L"Replace this SAMPLER instance's 32 samples, eight kits, live performance and CC macros?\n\nExport a backup first if you want to keep the current state.",L"Import MASHINA SAMPLER backup",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return;
        bool ok=false;
        try {
            std::vector<uint8_t> bytes;
            if(save)ok=mashinaExportMsb(getPluginInstancePointer(),bytes) && writeMsb(path,bytes);
            else ok=readMsb(path,bytes) && mashinaImportMsb(getPluginInstancePointer(),bytes.data(),uint32_t(bytes.size()));
        }catch(...){ok=false;}
        MessageBoxW(window,ok?(save?L"MSB backup exported.":L"MSB backup imported into this instance."):
                    (save?L"Export failed. Check the sample bank, kits and destination path.":L"Import failed. The previous sampler state has been retained."),
                    L"MASHINA SAMPLER",MB_OK|(ok?MB_ICONINFORMATION:MB_ICONERROR));
    }
    void turn(int i,int n) {
        if(!n)return;
        if(i==7) {
            master=std::max(0,std::min(1023,master+n*16));
            action(PanelMaster,0,master);
            if(bridge)bridge->master.store(master);
        } else {
            action(PanelEncoder,i,n);
        }
        InvalidateRect(window,nullptr,FALSE);
    }
    int keyAt(POINT p) {
        for(int i=0;i<15;++i)
            if(whiteKeys[i+1]-whiteKeys[i]==2 && hit(blackRect(i),p))return whiteKeys[i]+1;
        for(int i=0;i<16;++i)if(hit(whiteRect(i),p))return whiteKeys[i];
        return -1;
    }
    void paint(HDC dc) {
        RECT all=box(0,0,W,H);fill(dc,all,bg);
        HGDIOBJ original=SelectObject(dc,titleFont);
        label(dc,box(16,10,320,33),"MASHINA SAMPLER",orange,DT_LEFT);
        SelectObject(dc,font);
        fill(dc,importRect(),RGB(41,43,47));label(dc,importRect(),"IMPORT MSB",orange);
        fill(dc,exportRect(),RGB(41,43,47));label(dc,exportRect(),"EXPORT MSB",orange);
        fill(dc,box(116,49,308,256),RGB(7,8,9));
        // LCD is 240x240; scale uniformly, preserving actual firmware pixels.
        BITMAPINFO bmi{};bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth=240;bmi.bmiHeader.biHeight=-240;
        bmi.bmiHeader.biPlanes=1;bmi.bmiHeader.biBitCount=32;bmi.bmiHeader.biCompression=BI_RGB;
        for(unsigned i=0;i<240u*240u;++i) {
            unsigned v=frame.pixels[i],p=((v>>8)|(v<<8))&65535u;
            unsigned r=(p>>11)&31,g=(p>>5)&63,b=p&31;
            rgb[i]=((r*255/31)<<16)|((g*255/63)<<8)|(b*255/31);
        }
        SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,150,57,240,240,0,0,240,240,rgb,&bmi,DIB_RGB_COLORS,SRCCOPY);
        for(int i=0;i<14;++i) {
            RECT r=buttonRect(i);uint32_t mask=1u<<i;
            bool held=((latched|momentary)&mask)!=0,lit=(frame.buttons&mask)!=0,dim=(frame.dimButtons&mask)!=0;
            fill(dc,r,held?orange:lit?RGB(95,59,8):dim?RGB(47,40,29):RGB(41,43,47));
            label(dc,r,buttonNames[i],held?RGB(10,10,10):lit?orange:fg);
            if(latched&mask)fill(dc,box(r.left+3,r.bottom-5,8,2),RGB(255,240,200));
        }
        for(int i=0;i<8;++i) {
            RECT r=knobRect(i);fill(dc,r,RGB(33,35,39));
            label(dc,box(r.left,r.top,r.right-r.left,23),encoderNames[i],orange);
            if(i==7) {
                fill(dc,box(r.left+8,r.top+32,r.right-r.left-16,7),RGB(66,65,65));
                fill(dc,box(r.left+8,r.top+32,(r.right-r.left-16)*master/1023,7),orange);
                label(dc,box(r.left,r.top+48,r.right-r.left,20),"Drag / scroll",fg);
            }else{
                label(dc,box(r.left,r.top+23,(r.right-r.left)/2,r.bottom-r.top-23),"-",fg);
                label(dc,box((r.left+r.right)/2,r.top+23,(r.right-r.left)/2,r.bottom-r.top-23),"+",fg);
            }
        }
        for(int i=0;i<16;++i) {
            int k=whiteKeys[i];uint32_t m=1u<<k;RECT r=whiteRect(i);
            fill(dc,r,(keyMask&m)||(frame.keys&m)?orange:frame.dimKeys&m?RGB(188,164,128):RGB(221,220,213));
            char note[8];std::snprintf(note,sizeof(note),"%s%d",noteNames[k%12],3+(k+5)/12);
            label(dc,box(r.left,r.bottom-21,41,18),note,RGB(25,25,25));
        }
        for(int i=0;i<15;++i)if(whiteKeys[i+1]-whiteKeys[i]==2) {
            uint32_t m=1u<<(whiteKeys[i]+1);RECT r=blackRect(i);
            fill(dc,r,(keyMask&m)||(frame.keys&m)?orange:frame.dimKeys&m?RGB(88,67,39):RGB(22,24,28));
        }
        label(dc,box(16,452,671,16),"Click / drag / scroll controls    |    Shift-click button to hold, click again to release",RGB(170,171,176));
        SelectObject(dc,original);
    }
    LRESULT message(HWND hwnd,UINT msg,WPARAM w,LPARAM l) {
        POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};
        switch(msg) {
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);
            HDC mem=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,W,H);
            if(mem && bitmap){HGDIOBJ old=SelectObject(mem,bitmap);paint(mem);BitBlt(dc,0,0,W,H,mem,0,0,SRCCOPY);SelectObject(mem,old);}
            else paint(dc);
            if(bitmap)DeleteObject(bitmap);if(mem)DeleteDC(mem);EndPaint(hwnd,&ps);return 0;
        }
        case WM_TIMER:
            if(bridge) {
                unsigned g=bridge->generation.load(std::memory_order_acquire);
                if(generation!=g) {
                    generation=g;master=bridge->master.load();
                    latched=momentary=keyMask=0;drag=-1;carry=0;
                    if(GetCapture()==hwnd)ReleaseCapture();
                }
                bridge->copy(frame);
            }
            InvalidateRect(hwnd,nullptr,FALSE);return 0;
        case WM_LBUTTONDOWN:{
            SetFocus(hwnd);
            if(hit(importRect(),p)){transfer(false);return 0;}
            if(hit(exportRect(),p)){transfer(true);return 0;}
            for(int i=0;i<14;++i)if(hit(buttonRect(i),p)) {
                const uint32_t bit=1u<<i;
                if(latched&bit){latched&=~bit;buttons();}
                else if(w&MK_SHIFT){latched|=bit;buttons();}
                else{momentary=bit;buttons();SetCapture(hwnd);}
                InvalidateRect(hwnd,nullptr,FALSE);return 0;
            }
            int k=keyAt(p);
            if(k>=0){keyMask=1u<<k;keys();SetCapture(hwnd);return 0;}
            for(int i=0;i<8;++i)if(hit(knobRect(i),p)) {
                drag=i;lastY=p.y;carry=0;SetCapture(hwnd);
                if(i!=7 && p.y>=knobRect(i).top+23)turn(i,p.x<(knobRect(i).left+knobRect(i).right)/2?-1:1);
                return 0;
            }
            return 0;
        }
        case WM_MOUSEMOVE:
            if(drag>=0 && GetCapture()==hwnd) {
                carry+=lastY-p.y;lastY=p.y;
                int step=drag==7?3:7,n=carry/step;
                carry-=n*step;turn(drag,n);
            }else if(keyMask && GetCapture()==hwnd) {
                int k=keyAt(p);uint32_t m=k<0?0:1u<<k;
                if(m!=keyMask){keyMask=m;keys();}
            }
            return 0;
        case WM_LBUTTONUP:release();if(GetCapture()==hwnd)ReleaseCapture();return 0;
        case WM_CAPTURECHANGED:release();return 0;
        case WM_KILLFOCUS:releaseAll();return 0;
        case WM_MOUSEWHEEL:
            ScreenToClient(hwnd,&p);
            for(int i=0;i<8;++i)if(hit(knobRect(i),p)){turn(i,GET_WHEEL_DELTA_WPARAM(w)/WHEEL_DELTA);return 0;}
            return 0;
        case WM_GETDLGCODE:return DLGC_WANTCHARS;
        }
        return CallWindowProc(previous,hwnd,msg,w,l);
    }
public:
    MashinaUI():UI(W,H),bridge(getMashinaPanel(getPluginInstancePointer())) {
        HWND parent=reinterpret_cast<HWND>(getWindow().getNativeWindowHandle());
        if(!parent)return;
        font=CreateFontA(-13,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,"Segoe UI");
        titleFont=CreateFontA(-28,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,"Segoe UI");
        window=CreateWindowExA(0,"STATIC","MASHINA SAMPLER Panel",WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|WS_TABSTOP|SS_NOTIFY,0,0,W,H,parent,nullptr,GetModuleHandle(nullptr),nullptr);
        if(!window)return;
        SetWindowLongPtr(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
        previous=reinterpret_cast<WNDPROC>(SetWindowLongPtr(window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(&route)));
        if(bridge){bridge->copy(frame);master=bridge->master.load();generation=bridge->generation.load();bridge->visible.store(true);}
        SetTimer(window,1,33,nullptr);
    }
    ~MashinaUI() override {
        releaseAll();
        if(bridge){bridge->visible.store(false);}
        if(window && IsWindow(window)) {
            KillTimer(window,1);
            if(previous)SetWindowLongPtr(window,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(previous));
            SetWindowLongPtr(window,GWLP_USERDATA,0);
            DestroyWindow(window);
        }
        if(font)DeleteObject(font);if(titleFont)DeleteObject(titleFont);
    }
protected:
    void parameterChanged(uint32_t,float) override {}
};
UI* createUI(){return new MashinaUI();}
END_NAMESPACE_DISTRHO
