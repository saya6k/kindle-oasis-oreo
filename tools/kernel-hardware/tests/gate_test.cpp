#include "UsbGate.h"
#include "PosixChecks.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
using duet::Presence;
struct Fake : duet::Platform {
    std::map<std::string,std::string> props{{"ro.secure","1"},{"ro.adb.secure","1"},{"sys.duet.usb.phase","none"}};
    std::map<std::string,Presence> modules;
    std::set<std::string> live,drivers;
    std::string failset, random="0123456789abcdef0123456789abcdef";
    bool randomok=true, fs=false, android=false;
    int waits=0, delayed=0, randoms=0;
    std::string Get(const char* n) override { return props[n]; }
    bool Set(const char* n,const std::string& v) override { if (n==failset) return false;props[n]=v;return true; }
    Presence Module(const char* n) override { return modules.count(n)?modules[n]:Presence::Absent; }
    bool ModuleLive(const char* n) override { return live.count(n); }
    bool DriverBound(const char* n) override { return drivers.count(n); }
    bool FunctionFs() override { return fs; }
    bool AndroidUsb() override { return android; }
    bool RandomSerial(std::string* v) override { ++randoms;*v=random;return randomok; }
    void Wait() override { ++waits;if (delayed && waits==delayed) {live.insert("fsl_otg_arc");drivers.insert("fsl-usb2-otg");} }
    void otg() {live.insert("fsl_otg_arc");drivers.insert("fsl-usb2-otg");}
    void udc() {otg();live.insert("arcotg_udc");drivers.insert("fsl-usb2-udc");}
    void gadget() {udc();live.insert("g_android");android=true;fs=true;}
    void bound() {assert(duet::RunUsbGate(*this,"prepare"));otg();assert(duet::RunUsbGate(*this,"otg"));udc();assert(duet::RunUsbGate(*this,"udc"));gadget();assert(duet::RunUsbGate(*this,"gadget"));assert(props["sys.duet.usb.phase"]=="gadget-bound");}
};
void failed(Fake& f,const char* stage) { assert(!duet::RunUsbGate(f,stage));assert(f.props["sys.duet.usb.phase"]=="error"); }
int main() {
    // Every boot, no boot flag needed; only on a build whose adb requires authentication.
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));assert(f.props["sys.duet.usb.phase"]=="prepared");}
    for (const char* prop:{"ro.secure","ro.adb.secure"})
        for (const char* value:{"","0","true","2"}) {Fake f;f.props[prop]=value;failed(f,"prepare");}
    for (const char* m:{"fsl_otg_arc","arcotg_udc","g_android","g_ffs","g_ether","g_file_storage","g_serial"})
        for (Presence p:{Presence::Present,Presence::Error}) {Fake f;f.modules[m]=p;failed(f,"prepare");}
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));failed(f,"prepare");}
    // The chain, with a delayed OTG binding.
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));f.delayed=7;assert(duet::RunUsbGate(f,"otg"));assert(f.waits==7);f.udc();assert(duet::RunUsbGate(f,"udc"));f.gadget();assert(duet::RunUsbGate(f,"gadget"));assert(f.props["sys.duet.usb.phase"]=="gadget-bound");}
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));f.live.insert("fsl_otg_arc");failed(f,"otg");assert(f.waits==100);}
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));f.drivers.insert("fsl-usb2-otg");failed(f,"otg");assert(f.waits==100);}
    for (const char* stage:{"udc","gadget","serial","ffs","bogus"}) {Fake f;assert(duet::RunUsbGate(f,"prepare"));f.gadget();failed(f,stage);}
    // The gadget stage needs the module, its android_usb class and functionfs.
    for (int missing=0;missing<3;++missing) {
        Fake f;assert(duet::RunUsbGate(f,"prepare"));f.otg();assert(duet::RunUsbGate(f,"otg"));f.udc();assert(duet::RunUsbGate(f,"udc"));
        f.gadget();if (missing==0) f.live.erase("g_android");if (missing==1) f.android=false;if (missing==2) f.fs=false;
        failed(f,"gadget");assert(f.waits==100);
    }
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));f.otg();f.modules["g_serial"]=Presence::Present;failed(f,"otg");assert(f.waits==0);}
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));f.otg();f.props["ro.adb.secure"]="0";failed(f,"otg");}
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));f.otg();f.failset="sys.duet.usb.phase";assert(!duet::RunUsbGate(f,"otg"));assert(f.props["sys.duet.usb.phase"]=="prepared");}
    // The serial: made once, kept, never anything but 32 lowercase hex digits.
    {Fake f;f.bound();assert(duet::RunUsbGate(f,"serial"));assert(f.props["persist.duet.usb.serial"]==f.random);assert(f.randoms==1);assert(f.props["sys.duet.usb.phase"]=="ready");}
    {Fake f;f.props["persist.duet.usb.serial"]="fedcba9876543210fedcba9876543210";f.bound();assert(duet::RunUsbGate(f,"serial"));assert(f.randoms==0);assert(f.props["persist.duet.usb.serial"]=="fedcba9876543210fedcba9876543210");}
    for (const char* kept:{"", "0", "00000000000000000000000000000000", "0123456789abcdef0123456789abcdefx", "0123456789abcdef0123456789abcdeF"}) {
        Fake f;f.props["persist.duet.usb.serial"]=kept;f.bound();assert(duet::RunUsbGate(f,"serial"));assert(f.randoms==1);assert(f.props["persist.duet.usb.serial"]==f.random);
    }
    for (const char* token:{"", "0", "00000000000000000000000000000000", "0123456789abcdef0123456789abcdefx", "0123456789abcdef0123456789abcdeF", "../../../../../../../../../../xx"}) {
        Fake f;f.random=token;f.bound();failed(f,"serial");
    }
    {Fake f;f.randomok=false;f.bound();failed(f,"serial");}
    {Fake f;f.failset="persist.duet.usb.serial";f.bound();failed(f,"serial");}
    {Fake f;f.bound();f.android=false;failed(f,"serial");}
    {Fake f;assert(duet::RunUsbGate(f,"prepare"));failed(f,"serial");assert(f.randoms==0);}
    char root[]="/tmp/duet-usb-test-XXXXXX";assert(mkdtemp(root));std::string dir=root;
    const std::string file=dir+"/state", target=dir+"/target", wrong=dir+"/wrong", link=dir+"/driver";
    mkdir(target.c_str(),0700);mkdir(wrong.c_str(),0700);
    assert(duet::DirectoryPresence(target)==Presence::Present);
    assert(duet::DirectoryPresence(dir+"/absent")==Presence::Absent);
    {std::ofstream f(file);f<<"live\n";}
    assert(duet::DirectoryPresence(file)==Presence::Error);
    std::string text="unchanged";assert(duet::ReadSmallFile(file,32,&text)&&text=="live\n");
    text="unchanged";assert(!duet::ReadSmallFile(file,2,&text)&&text=="unchanged");
    assert(symlink(target.c_str(),link.c_str())==0);
    assert(duet::ExactBinding(link,target));assert(!duet::ExactBinding(link,wrong));assert(!duet::ExactBinding(target,target));
    assert(duet::DirectoryPresence(link)==Presence::Error);assert(!duet::ReadSmallFile(link,32,&text));
    assert(duet::ContainsFunctionFs("nodev\tfunctionfs\n"));
    for (const char* s:{"functionfs\n","nodev functionfs_extra\n","nodev functionfs extra\n","nodev configfs\n"}) assert(!duet::ContainsFunctionFs(s));
    std::string serial="preserve";assert(!duet::ReadRandomSerial(file,&serial)&&serial=="preserve");
    {std::ofstream f(file,std::ios::binary);for(int i=0;i<16;++i)f.put(static_cast<char>(i));}
    assert(duet::ReadRandomSerial(file,&serial)&&serial=="000102030405060708090a0b0c0d0e0f");
    unlink(link.c_str());unlink(file.c_str());rmdir(target.c_str());rmdir(wrong.c_str());rmdir(root);
    puts("USB gate and POSIX checks passed");
}
