// Nomes que os cabeçalhos do Windows (wingdi.h, winuser.h) põem no espaço global.
// O checar-krita.sh inclui este arquivo para um "Ellipse" nosso, igual ao deles, dar
// erro aqui em segundos e não depois de 40 minutos de build (aconteceu em 27/12/2026).
#pragma once
// O minwindef.h apaga estas duas palavras do código inteiro ("qreal far = 0" vira
// "qreal = 0"). Foi o erro da build de 28/12/2026.
#define far
#define near
extern "C" {
int Ellipse(void *, int, int, int, int);
int Rectangle(void *, int, int, int, int);
int RoundRect(void *, int, int, int, int, int, int);
int Polygon(void *, const void *, int);
int Polyline(void *, const void *, int);
int PolyBezier(void *, const void *, unsigned);
int Arc(void *, int, int, int, int, int, int, int, int);
int Pie(void *, int, int, int, int, int, int, int, int);
int Chord(void *, int, int, int, int, int, int, int, int);
int LineTo(void *, int, int);
int BeginPath(void *);
int FillPath(void *);
int StrokePath(void *);
int GetPath(void *, void *, void *, int);
int CloseWindow(void *);
int ShowWindow(void *, int);
int GetMessage(void *, void *, unsigned, unsigned);
int LoadImage(void *, const void *, unsigned, int, int, unsigned);
int DrawText(void *, const void *, int, void *, unsigned);
int CopyRect(void *, const void *);
int FrameRect(void *, const void *, void *);
int OffsetRect(void *, int, int);
int InflateRect(void *, int, int);
}
