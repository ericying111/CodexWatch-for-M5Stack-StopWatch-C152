#pragma once
// Private to watch_link.hpp. Neither task identity nor title pixels go to NVS.
cw::Deck deck;
cw::Task displayed;
cw::TitleWait titleWait;
String metaQuery, tileQuery;
int queryPC=-1;
bool verifying=false;
uint32_t queriedAt=0, tileAt=0;
uint64_t tileWanted=0;
constexpr unsigned tileBytes=1200, capacity=64;
struct Tile { uint64_t key; uint8_t data[tileBytes]; };
Tile *tiles=nullptr;
unsigned writeTile=0;
void failSwitch();

void cancelQuery() {
    metaQuery=""; queryPC=-1; verifying=false;
    tileQuery=""; tileWanted=0;
}
void resetMulti() {
    cancelQuery();
    if(!deck.ready) return;
    deck.clear(); displayed=cw::Task{}; titleWait=cw::TitleWait{}; writeTile=0;
    if(tiles) memset(tiles,0,sizeof(Tile)*capacity);
    dirty=true;
}
const uint8_t *pixels(uint64_t key) {
    if (tiles && key) for(unsigned i=0;i<capacity;i++)
        if (tiles[i].key==key) return tiles[i].data;
    return nullptr;
}
template<class Screen> void drawChatTitle(Screen &g,int x,int y) {
    const uint8_t *src=pixels(displayed.tile);
    if (!src) {
        if(titleWait.allowNumber() && (displayed.number || state!="IDLE")) {
            char label[16];
            snprintf(label,sizeof(label),"#%u",displayed.number?unsigned(displayed.number):1U);
            g.drawString(label,x,y-137);
        }
        return;
    }
    const uint16_t gray[]={TFT_BLACK,g.color565(85,85,85),g.color565(170,170,170),TFT_WHITE};
    for(int j=0;j<24;j++) for(int i=0;i<200;i+=4) {
        uint8_t b=*src++;
        if (!b) continue;
        for (int k=0;k<4;k++,b<<=2)
            if (b>>6) g.drawPixel(x-100+i+k,y-155+j,gray[b>>6]);
    }
}
void showTask(uint32_t now) {
    const auto t=deck.current();
    bool different=t.id!=displayed.id;
    if (different) {motionAt=now;dirty=true;}
    if (displayed.tile!=t.tile || displayed.number!=t.number) dirty=true;
    if (titleWait.update(t.tile,pixels(t.tile)!=nullptr,now)) dirty=true;
    const char *states[]={"IDLE","RUNNING","APPROVAL","DONE","ERROR"};
    setState(states[unsigned(t.kind)],t.kind==cw::Kind::Waiting?"input":"-");
    if (different && t.kind==cw::Kind::Done) {
        // The saved elapsed time belongs to the digits, not the entry arc.
        finalSweep=0;
        startDoneSweep=true;
    }
    elapsed=t.elapsed; runningClock=t.clock; displayed=t;
}
// USB read-only attestation. Only the paired PC can match this challenge
// to the current task, its title tile and the last reported elapsed time.
void checkView(const String &line) {
    if(line.length()!=20) return;
    for(int n=4;n<20;n++) if(!isxdigit(static_cast<unsigned char>(line[n]))) return;
    const bool live=page!=Page::Portal && !offline() && received && millis()-received<=timeoutMs;
    const bool multi=live && deck.ready;
    int activeCount=0, readyCount=0;
    if (multi) for(int i=0;i<deck.count;++i) {
        if(deck.rows[i].kind==cw::Kind::Idle) continue;
        ++activeCount;
        if(pixels(deck.rows[i].tile)) ++readyCount;
    }
    char fields[72], hidden[80];
    const bool titled=multi && pixels(displayed.tile);
    snprintf(fields,sizeof(fields),"%s %d %d %d %d %d",cw::firmwareVersion,
             multi?3:live?2:0,activeCount,readyCount,page==Page::Face?1:0,titled?1:0);
    snprintf(hidden,sizeof(hidden),"%08x%08x|%08x%08x|%u|%u",
             unsigned(displayed.id>>32),unsigned(displayed.id),
             unsigned(displayed.tile>>32),unsigned(displayed.tile),
             unsigned(displayed.kind),unsigned(displayed.elapsed));
    String proof=multi ? mac(cw::active,"CW-VIEW|"+line.substring(4)+"|"+fields+"|"+hidden) : String("-");
    Serial.printf("CW/1 VIEW %s %s\r\n",fields,proof.c_str());
}
void askMulti(int i,uint32_t now,bool switching) {
    queryPC=i; queriedAt=now; verifying=switching;
    if (switching) {tileQuery="";tileWanted=0;}
    metaQuery="CW3|"+nonce()+"|0000000000000000";
    sendSigned(i,endpoints[i].ip,metaQuery);
}
bool openFrame(int i,const String &query,const uint8_t *wire,int len,uint8_t *out) {
    if (len<30 || query.length()!=37) return false;
    uint8_t aad[39]={wire[0],wire[1]};
    memcpy(aad+2,query.c_str(),37);
    String hex=mac(i,"CW3-AES-256-GCM");
    if(hex.length()!=64) return false;
    uint8_t key[32];
    for(int j=0;j<32;j++) key[j]=strtoul(hex.substring(j*2,j*2+2).c_str(),nullptr,16);
    mbedtls_gcm_context ctx;
    mbedtls_gcm_init(&ctx);
    int result=mbedtls_gcm_setkey(&ctx,MBEDTLS_CIPHER_ID_AES,key,256);
    if(!result)
        result=mbedtls_gcm_auth_decrypt(&ctx,len-30,wire+2,12,
             aad,sizeof(aad),
             wire+len-16,16,wire+14,out);
    mbedtls_gcm_free(&ctx);
    return result==0;
}
void receiveMulti(const uint8_t *wire,int len,const IPAddress &source,uint32_t now) {
    static uint8_t plain[1374];
    if (len<30 || len>1404) return;
    if(wire[0]=='T') {
        int i=cw::active;
        if (!deck.ready || pending>=0 || !validPC(i) || source!=endpoints[i].ip ||
            !tileWanted || !tiles || len!=tileBytes+30 || now-tileAt>600 ||
            !openFrame(i,tileQuery,wire,len,plain)) return;
        Tile &t=tiles[writeTile++%capacity];
        t.key=tileWanted; memcpy(t.data,plain,tileBytes);
        if(t.key==displayed.tile) dirty=true;
        tileWanted=0; tileQuery="";
        memset(plain,0,tileBytes);
        return;
    }
    const int i=queryPC;
    if (!validPC(i) || source!=endpoints[i].ip || now-queriedAt>=2500 ||
        (verifying ? pending!=i || page!=Page::Devices : pending>=0 || i!=cw::active) ||
        !openFrame(i,metaQuery,wire,len,plain)) return;
    static cw::Frame frame;
    if(!frame.parse(plain,len-30)) return;
    metaQuery=""; queryPC=-1; challenge="";
    if(verifying) {
        if(now-pendingAt>=2500 || frame.offline || !cw::selectDevice(i)) {failSwitch();return;}
        clearTask(); showFiveHour=false; pending=-1; verifyNonce="";
        outcome=Result::Selected; outcomeAt=polled=now;
        feedback(Cue::Switch);
    }
    received=now; endpoints[i].seen=now; dirty=true;
    if(frame.offline) {lostPC("OFFLINE");return;}
    weekly.pct=frame.week; weekly.seconds=frame.weekSecs;
    fiveHour.pct=frame.hours; fiveHour.seconds=frame.hourSecs; oldQuota=frame.stale;
    deck.receive(frame,now);
    announcements.received(now);
}
uint64_t missingTile() {
    if (displayed.tile && !pixels(displayed.tile)) return displayed.tile;
    for(int i=0;i<deck.count;i++) {
        uint64_t k=deck.rows[i].tile;
        if (k && !pixels(k)) return k;
    }
    for(int i=0;i<deck.queued;i++) {
        uint64_t k=deck.queue[i].task.tile;
        if (k && !pixels(k)) return k;
    }
    return 0;
}
void tickMulti(uint32_t now) {
    // A separate, delayed challenge keeps older PCs usable. Do not downgrade
    // a healthy CW3 connection on a single dropped packet.
    if (validPC(queryPC) && now-queriedAt>=450 && (verifying || !deck.ready)) {
        String &legacy=verifying ? verifyNonce : challenge;
        if (!legacy.length() && (verifying ? pending==queryPC : queryPC==cw::active && pending<0)) {
            legacy="CW2|"+nonce();
            sendSigned(queryPC,endpoints[queryPC].ip,legacy);
        }
    }
    static uint32_t previous=0;
    if(deck.ready && deck.showing && page==Page::Devices) deck.shownAt+=now-previous;
    previous=now;
    if(!deck.ready || pending>=0 || !validPC(cw::active)) return;
    const cw::Kind notice=deck.tick(now);
    showTask(now);
    if (notice!=cw::Kind::Idle) {
        wake();
        feedback(notice==cw::Kind::Done ? Cue::Done :
                 notice==cw::Kind::Waiting ? Cue::Waiting : Cue::Error);
    }
    if (now-tileAt<(tileWanted?400U:35U)) return;
    tileWanted=missingTile();
    if(!tileWanted) return;
    if(!tiles) tiles=static_cast<Tile*>(ps_calloc(capacity,sizeof(Tile)));
    tileAt=now;
    if (!tiles) return;
    char token[17];
    snprintf(token,sizeof(token),"%08x%08x",unsigned(tileWanted>>32),unsigned(tileWanted));
    tileQuery="CW3|"+nonce()+"|"+token;
    sendSigned(cw::active,endpoints[cw::active].ip,tileQuery);
}
