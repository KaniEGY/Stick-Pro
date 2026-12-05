/* SPDX-License-Identifier: GPL-2.0-or-later */
#include "StickProNativeSound.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
namespace StickProNativeSound {
Player::~Player(){stop();}
bool Player::available() const{return waveOutGetNumDevs()>0;}
void Player::stop(){
    if(!active.empty()){
        PlaySoundA(nullptr,nullptr,0);
        active.clear();
    }
}
bool Player::play(const char *wav,std::size_t size,int globalVolume,int eventVolume){
    if(!available()||globalVolume<=0||eventVolume<=0)return false;
    auto next=scaledPcm(wav,size,globalVolume,eventVolume);
    if(next.empty())return false;
    stop();
    active=std::move(next);
    if(!PlaySoundA(active.data(),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT)){
        active.clear();
        return false;
    }
    return true;
}
}
