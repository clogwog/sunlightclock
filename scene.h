#ifndef SCENE_H
#define SCENE_H

// Offline preview builds a tiny Canvas. The Pi build uses hzeller's Canvas.
#ifdef SUNLIGHT_OFFLINE

class Canvas
{
public:
    Canvas()
    {
        Clear();
    }

    void SetPixel(int x, int y, int r, int g, int b)
    {
        if (x < 0 || y < 0 || x >= 32 || y >= 32)
        {
            return;
        }
        if (r < 0)
        {
            r = 0;
        }
        if (g < 0)
        {
            g = 0;
        }
        if (b < 0)
        {
            b = 0;
        }
        if (r > 255)
        {
            r = 255;
        }
        if (g > 255)
        {
            g = 255;
        }
        if (b > 255)
        {
            b = 255;
        }
        m_r[y][x] = r;
        m_g[y][x] = g;
        m_b[y][x] = b;
    }

    void Clear()
    {
        Fill(0, 0, 0);
    }

    void Fill(int r, int g, int b)
    {
        int y;
        int x;
        for (y = 0; y < 32; y++)
        {
            for (x = 0; x < 32; x++)
            {
                m_r[y][x] = r;
                m_g[y][x] = g;
                m_b[y][x] = b;
            }
        }
    }

    int m_r[32][32];
    int m_g[32][32];
    int m_b[32][32];
};

#else

#include "led-matrix.h"
using rgb_matrix::Canvas;

#endif

// year/month/day/hour/minute/second are Australia/Melbourne civil time.
// millis is 0..999 and drives twinkle and wing flap.
// dt is seconds since the previous frame. Bird flight uses this, not the clock.
void DrawSky(Canvas* canvas, int year, int month, int day, int hour, int minute, int second, int millis, float dt);

// Break a UTC unix time into Melbourne civil time, including DST.
void MelbourneFromUnix(long utc, int& year, int& month, int& day, int& hour, int& minute, int& second);

// Print a few known sun/moon/calendar checks. Returns 0 when they pass.
int SkySelfCheck();

#endif
