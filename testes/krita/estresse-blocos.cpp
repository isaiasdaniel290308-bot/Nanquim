// Precisa de um Krita compilado (libkritaimage): não entra em checar.sh.
// Pinta, desfaz, copia, salva e lê em quatro threads enquanto outras guardam os blocos no disco.
//   ./estresse-blocos 60     (segundos; o resultado tem de ser ERROS 0)
#include <sstream>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QRandomGenerator>
#include <QThread>
#include <QBuffer>
#include <atomic>
#include <thread>
#include <cstdio>
#include <unistd.h>
#include <KoColorSpaceRegistry.h>
#include <kis_paint_device.h>
#include <kis_paint_device_writer.h>
#include <kis_datamanager.h>
#include <kis_transaction.h>
#include <kundo2command.h>
#include "tiles3/kis_tile_data_store.h"
struct W : KisPaintDeviceWriter { QByteArray d; bool write(const QByteArray&b) override{d+=b;return true;} bool write(const char*b,qint64 n) override{d.append(b,n);return true;} };
int main(int c,char**v){ QCoreApplication a(c,v); const KoColorSpace*cs=KoColorSpaceRegistry::instance()->rgb8();
  const int S=1024; std::atomic<bool> fim{false}; std::atomic<long> guardados{0}, erros{0}, ops{0}, desf{0};
  const int T=4; QVector<KisPaintDeviceSP> dev(T); for(auto&d:dev) d=new KisPaintDevice(cs);
  std::thread dorme[2]; for(auto&t:dorme) t=std::thread([&]{ int i=0; while(!fim){ guardados+=dev[i++%T]->dataManager()->hibernate(); if(i%7==0) std::this_thread::yield(); } });
  std::thread piscina([&]{ while(!fim){ QThread::msleep(30); KisDataManager::releaseInternalPools(); } });
  std::vector<std::thread> th; const int seg=atoi(v[1]);
  for(int k=0;k<T;k++) th.emplace_back([&,k]{ QRandomGenerator r(k+1); QVector<quint32> modelo(S*S,0), antes, lido(S*S); auto p=dev[k]; QElapsedTimer t; t.start();
    while(t.elapsed()<seg*1000){ const int op=r.bounded(6); const int x=r.bounded(S-1),y=r.bounded(S-1),w=1+r.bounded(S-x),h=1+r.bounded(S-y);
      if(op<=2){ antes=modelo; quint32 cor=r.generate()|0xff000000u; const bool liso=r.bounded(2); QVector<quint32> b(w*h); for(int i=0;i<w*h;i++) b[i]=liso?cor:(cor^(i*2654435761u))|0xff000000u;
          KisTransaction tr(p); p->writeBytes((quint8*)b.data(),QRect(x,y,w,h)); QScopedPointer<KUndo2Command> u(tr.endAndTake()); 
          for(int j=0;j<h;j++) memcpy(&modelo[(y+j)*S+x],&b[j*w],w*4);
          if(r.bounded(3)==0){ u->redo(); u->undo(); modelo=antes; desf++; if(r.bounded(2)){ u->redo(); for(int j=0;j<h;j++) memcpy(&modelo[(y+j)*S+x],&b[j*w],w*4);} } }
      else if(op==3){ W wr; p->write(wr); QBuffer q(&wr.d); q.open(QIODevice::ReadOnly); KisPaintDeviceSP n=new KisPaintDevice(cs); n->read(&q); n->readBytes((quint8*)lido.data(),QRect(0,0,S,S)); if(memcmp(lido.data(),modelo.data(),S*S*4)) erros++; 
          // pinta na cópia lida (blocos lisos compartilhados): o vizinho não pode mudar
          quint32 um=0xff112233u; n->writeBytes((quint8*)&um,QRect(x,y,1,1)); QVector<quint32> m2=modelo; m2[y*S+x]=um; n->readBytes((quint8*)lido.data(),QRect(0,0,S,S)); if(memcmp(lido.data(),m2.data(),S*S*4)) erros++; }
      else if(op==4){ KisPaintDeviceSP n=new KisPaintDevice(*p); n->dataManager()->hibernate(); n->readBytes((quint8*)lido.data(),QRect(0,0,S,S)); if(memcmp(lido.data(),modelo.data(),S*S*4)) erros++; }
      else { p->readBytes((quint8*)lido.data(),QRect(0,0,S,S)); if(memcmp(lido.data(),modelo.data(),S*S*4)) erros++; }
      ops++; } });
  for(auto&t:th) t.join(); fim=true; for(auto&t:dorme) t.join(); piscina.join();
  std::printf("%ld operacoes, %ld desfeitas, %ld blocos guardados, ERROS %ld\n",ops.load(),desf.load(),guardados.load(),erros.load()); fflush(stdout); _exit(erros?1:0); }
