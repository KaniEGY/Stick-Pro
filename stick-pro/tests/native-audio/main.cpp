/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "StickProNativeSound.h"
#include <cstdlib>
#include <iostream>
#include <cstring>
static void check(bool ok,const char *s){if(!ok){std::cerr<<s<<'\n';std::exit(1);}}
int main(){
    unsigned char bytes[]={82,73,70,70,40,0,0,0,87,65,86,69,102,109,116,32,16,0,0,0,1,0,1,0,34,86,0,0,68,172,0,0,2,0,16,0,100,97,116,97,4,0,0,0,0,64,0,192};
    const char *wav=reinterpret_cast<const char*>(bytes);
    auto full=StickProNativeSound::scaledPcm(wav,sizeof(bytes),100,100);
    check(full.size()==sizeof(bytes)&&std::memcmp(full.data(),wav,sizeof(bytes))==0,"full gain");
    auto half=StickProNativeSound::scaledPcm(wav,sizeof(bytes),50,100);
    check(half.size()==sizeof(bytes)&&static_cast<unsigned char>(half[45])==32&&static_cast<unsigned char>(half[47])==224,"signed half gain");
    auto quarter=StickProNativeSound::scaledPcm(wav,sizeof(bytes),50,50);
    check(quarter.size()==sizeof(bytes)&&static_cast<unsigned char>(quarter[45])==16&&static_cast<unsigned char>(quarter[47])==240,"combined volume");
    auto muted=StickProNativeSound::scaledPcm(wav,sizeof(bytes),0,100);
    check(muted.size()==sizeof(bytes)&&muted[44]==0&&muted[45]==0&&muted[46]==0&&muted[47]==0,"mute");
    check(StickProNativeSound::scaledPcm(wav,43,100,100).empty(),"truncated");
    bytes[40]=8;
    check(StickProNativeSound::scaledPcm(wav,sizeof(bytes),100,100).empty(),"invalid sample count");
#ifdef _WIN32
    StickProNativeSound::Player player;
    check(!player.play(nullptr,0,100,100),"reject invalid audio");
    player.stop();
    std::cout<<"Native output device available: "<<player.available()<<'\n';
#endif
    std::cout<<"Native audio PCM tests passed\n";
}
