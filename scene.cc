#include "scene.h"

#include <math.h>
#include <stdio.h>

// Melbourne. East-positive longitude. The panel faces north, so east is right
// and west (the tree) is left. Sun and moon ride that arc; height is elevation.

static const float PI = 3.14159265f;
static const float RAD = 0.01745329252f;
static const float LAT_DEG = -37.81f;
static const float LON_DEG = 144.96f;
static const int PANEL = 32;
static const int GROUND_Y = 26;

static int g_r[32][32];
static int g_g[32][32];
static int g_b[32][32];

static float Floorf(float x)
{
    return (float)floor((double)x);
}

static float Sinf(float x)
{
    return (float)sin((double)x);
}

static float Cosf(float x)
{
    return (float)cos((double)x);
}

static float Sqrtf(float x)
{
    if (x < 0.0f)
    {
        return 0.0f;
    }
    return (float)sqrt((double)x);
}

static float WrapPi(float a)
{
    float turns = a / (2.0f * PI);
    turns = turns - Floorf(turns);
    if (turns < 0.0f)
    {
        turns = turns + 1.0f;
    }
    a = turns * (2.0f * PI);
    if (a > PI)
    {
        a = a - (2.0f * PI);
    }
    return a;
}

static float Wrap360(float d)
{
    d = d - Floorf(d / 360.0f) * 360.0f;
    if (d < 0.0f)
    {
        d = d + 360.0f;
    }
    return d;
}

static float Sin(float x)
{
    return Sinf(WrapPi(x));
}

static float Cos(float x)
{
    return Cosf(WrapPi(x));
}

static float Atan(float x)
{
    float z = x;
    float a;
    float s;
    float p;
    if (z < 0.0f)
    {
        z = -z;
    }
    a = z;
    if (z > 1.0f)
    {
        a = 1.0f / z;
    }
    s = a * a;
    p = a * (0.9998660f + s * (-0.3302995f + s * (0.1801410f + s * (-0.0851330f + s * 0.0208351f))));
    if (z > 1.0f)
    {
        p = 1.57079632679f - p;
    }
    if (x < 0.0f)
    {
        p = -p;
    }
    return p;
}

static float Atan2(float y, float x)
{
    if (x > 0.0f)
    {
        return Atan(y / x);
    }
    if (x < 0.0f)
    {
        if (y >= 0.0f)
        {
            return Atan(y / x) + PI;
        }
        return Atan(y / x) - PI;
    }
    if (y > 0.0f)
    {
        return PI * 0.5f;
    }
    if (y < 0.0f)
    {
        return -PI * 0.5f;
    }
    return 0.0f;
}

static float Asin(float x)
{
    float d;
    if (x < -1.0f)
    {
        x = -1.0f;
    }
    if (x > 1.0f)
    {
        x = 1.0f;
    }
    d = Sqrtf(1.0f - x * x);
    if (d < 0.0000001f)
    {
        if (x > 0.0f)
        {
            return PI * 0.5f;
        }
        return -PI * 0.5f;
    }
    return Atan(x / d);
}

static float Acos(float x)
{
    if (x < -1.0f)
    {
        x = -1.0f;
    }
    if (x > 1.0f)
    {
        x = 1.0f;
    }
    return (PI * 0.5f) - Asin(x);
}

static float Tan(float x)
{
    float c = Cos(x);
    if (c > -0.0001f && c < 0.0001f)
    {
        if (c < 0.0f)
        {
            return -100000.0f;
        }
        return 100000.0f;
    }
    return Sin(x) / c;
}

static int Clamp255(int v)
{
    if (v < 0)
    {
        return 0;
    }
    if (v > 255)
    {
        return 255;
    }
    return v;
}

static int Luma(int r, int g, int b)
{
    return (299 * r + 587 * g + 114 * b) / 1000;
}

static long DaysFromCivil(int y, int m, int d)
{
    int era;
    unsigned yoe;
    unsigned doy;
    unsigned doe;
    if (m <= 2)
    {
        y = y - 1;
    }
    if (y >= 0)
    {
        era = y / 400;
    }
    else
    {
        era = (y - 399) / 400;
    }
    yoe = (unsigned)(y - era * 400);
    if (m > 2)
    {
        doy = (153 * (m - 3) + 2) / 5 + d - 1;
    }
    else
    {
        doy = (153 * (m + 9) + 2) / 5 + d - 1;
    }
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (long)era * 146097L + (long)doe - 719468L;
}

static void CivilFromDays(long z, int& y, int& m, int& d)
{
    long era;
    unsigned doe;
    unsigned yoe;
    unsigned doy;
    unsigned mp;
    z += 719468L;
    if (z >= 0)
    {
        era = z / 146097L;
    }
    else
    {
        era = (z - 146096L) / 146097L;
    }
    doe = (unsigned)(z - era * 146097L);
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = (int)yoe + (int)era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    d = (int)(doy - (153 * mp + 2) / 5 + 1);
    if (mp < 10)
    {
        m = (int)mp + 3;
    }
    else
    {
        m = (int)mp - 9;
    }
    if (m <= 2)
    {
        y = y + 1;
    }
}

static int Weekday(int y, int m, int d)
{
    long days = DaysFromCivil(y, m, d);
    int w = (int)((days + 4) % 7);
    if (w < 0)
    {
        w = w + 7;
    }
    return w;
}

static int FirstSunday(int y, int m)
{
    int wd = Weekday(y, m, 1);
    if (wd == 0)
    {
        return 1;
    }
    return 1 + (7 - wd);
}

static long UnixUtc(int y, int m, int d, int hh, int mm, int ss)
{
    return DaysFromCivil(y, m, d) * 86400L + (long)hh * 3600L + (long)mm * 60L + (long)ss;
}

// Local civil clock -> hours east of UTC. DST: first Sunday in October 02:00
// AEST through first Sunday in April 03:00 AEDT.
static int OffsetForLocal(int y, int m, int d, int hh, int mm)
{
    (void)mm;
    int sun;
    if (m > 4 && m < 10)
    {
        return 10;
    }
    if (m > 10 || m < 4)
    {
        return 11;
    }
    if (m == 10)
    {
        sun = FirstSunday(y, 10);
        if (d > sun)
        {
            return 11;
        }
        if (d < sun)
        {
            return 10;
        }
        if (hh < 2)
        {
            return 10;
        }
        return 11;
    }
    sun = FirstSunday(y, 4);
    if (d > sun)
    {
        return 10;
    }
    if (d < sun)
    {
        return 11;
    }
    if (hh < 3)
    {
        return 11;
    }
    return 10;
}

static int OffsetForUtc(long utc)
{
    long days;
    int sod;
    int y;
    int m;
    int d;
    int sun_oct;
    int sun_apr;
    long start;
    long end;
    days = utc / 86400L;
    sod = (int)(utc % 86400L);
    if (sod < 0)
    {
        sod = sod + 86400;
        days = days - 1;
    }
    CivilFromDays(days, y, m, d);
    sun_oct = FirstSunday(y, 10);
    sun_apr = FirstSunday(y, 4);
    start = UnixUtc(y, 10, sun_oct, 2, 0, 0) - 10L * 3600L;
    end = UnixUtc(y, 4, sun_apr, 3, 0, 0) - 11L * 3600L;
    if (utc >= start || utc < end)
    {
        return 11;
    }
    return 10;
}

void MelbourneFromUnix(long utc, int& year, int& month, int& day, int& hour, int& minute, int& second)
{
    int off = OffsetForUtc(utc);
    long local = utc + (long)off * 3600L;
    long days = local / 86400L;
    int sod = (int)(local % 86400L);
    if (sod < 0)
    {
        sod = sod + 86400;
        days = days - 1;
    }
    CivilFromDays(days, year, month, day);
    hour = sod / 3600;
    minute = (sod % 3600) / 60;
    second = sod % 60;
}

// Days since J2000 noon, accurate in 32-bit float.
static float JulianDay(int y, int m, int d, int hh, int mm, int ss)
{
    int tz = OffsetForLocal(y, m, d, hh, mm);
    int sod = hh * 3600 + mm * 60 + ss;
    int utc_sod = sod - tz * 3600;
    int shift = 0;
    long utc_days;
    float frac;
    if (utc_sod < 0)
    {
        utc_sod = utc_sod + 86400;
        shift = -1;
    }
    if (utc_sod >= 86400)
    {
        utc_sod = utc_sod - 86400;
        shift = 1;
    }
    utc_days = DaysFromCivil(y, m, d) + shift;
    frac = (float)utc_sod / 86400.0f;
    return (float)(utc_days - 10957L) + frac - 0.5f;
}

static void Horizontal(float djd, float ra, float dec, float& elev, float& az)
{
    float lw = RAD * (-LON_DEG);
    float phi = RAD * LAT_DEG;
    float n = Floorf(djd);
    float f = djd - n;
    float deg = 280.16f + 0.9856235f * djd + 360.0f * f;
    float H;
    float az_sc;
    deg = Wrap360(deg);
    H = deg * RAD - lw - ra;
    H = WrapPi(H);
    elev = Asin(Sin(phi) * Sin(dec) + Cos(phi) * Cos(dec) * Cos(H)) / RAD;
    az_sc = Atan2(Sin(H), Cos(H) * Sin(phi) - Tan(dec) * Cos(phi));
    az = Wrap360(az_sc / RAD + 180.0f);
}

static void SunAndMoon(int y, int m, int d, int hh, int mm, int ss, float& sun_elev, float& sun_az, float& moon_elev, float& moon_az, float& moon_frac)
{
    float djd = JulianDay(y, m, d, hh, mm, ss);
    float obl = RAD * 23.4397f;
    float M = RAD * (357.5291f + 0.98560028f * djd);
    float C = RAD * (1.9148f * Sin(M) + 0.02f * Sin(2.0f * M) + 0.0003f * Sin(3.0f * M));
    float L = M + C + RAD * 102.9372f + PI;
    float sdec = Asin(Sin(obl) * Sin(L));
    float sra = Atan2(Sin(L) * Cos(obl), Cos(L));
    float Lm = RAD * (218.316f + 13.176396f * djd);
    float Mm = RAD * (134.963f + 13.064993f * djd);
    float F = RAD * (93.272f + 13.229350f * djd);
    float l = Lm + RAD * 6.289f * Sin(Mm);
    float b = RAD * 5.128f * Sin(F);
    float dist = 385001.0f - 20905.0f * Cos(Mm);
    float mdec = Asin(Sin(b) * Cos(obl) + Cos(b) * Sin(obl) * Sin(l));
    float mra = Atan2(Sin(l) * Cos(obl) - Tan(b) * Sin(obl), Cos(l));
    float sep;
    float inc;
    Horizontal(djd, sra, sdec, sun_elev, sun_az);
    Horizontal(djd, mra, mdec, moon_elev, moon_az);
    sep = Acos(Sin(sdec) * Sin(mdec) + Cos(sdec) * Cos(mdec) * Cos(sra - mra));
    inc = Atan2(149598000.0f * Sin(sep), dist - 149598000.0f * Cos(sep));
    moon_frac = (1.0f + Cos(inc)) / 2.0f;
    if (moon_frac < 0.0f)
    {
        moon_frac = 0.0f;
    }
    if (moon_frac > 1.0f)
    {
        moon_frac = 1.0f;
    }
}

static void SkyToPanel(float az, float elev, float& x, float& y)
{
    float east = Sin(az * RAD);
    float u;
    // East is +x. The first 18 degrees climb off the horizon and over the roof;
    // the rest of the arc stays in the open sky under the clock.
    x = 16.0f + east * 12.8f;
    if (elev <= 0.0f)
    {
        y = 25.2f - (elev / 78.0f) * 16.2f;
        return;
    }
    if (elev < 18.0f)
    {
        y = 25.2f - (elev / 18.0f) * 11.0f;
        return;
    }
    u = (elev - 18.0f) / 57.0f;
    if (u > 1.0f)
    {
        u = 1.0f;
    }
    y = 14.2f - u * 3.2f;
}

// Sky stops: y*100, r, g, b. Twelve palettes, night through dusk.
static const int PAL_OFF[12] = {0, 4, 8, 13, 18, 22, 26, 30, 34, 39, 44, 49};
static const int PAL_LEN[12] = {4, 4, 5, 5, 4, 4, 4, 4, 5, 5, 5, 4};
static const int PAL[212] = {
    0, 8, 6, 36, 45, 12, 8, 48, 75, 18, 10, 58, 100, 22, 12, 52,
    0, 8, 6, 36, 45, 12, 8, 48, 75, 18, 10, 58, 100, 24, 12, 54,
    0, 14, 8, 42, 35, 36, 14, 72, 62, 80, 24, 90, 82, 130, 40, 80, 100, 160, 60, 64,
    0, 70, 40, 110, 30, 180, 60, 110, 55, 255, 90, 70, 78, 255, 140, 50, 100, 255, 190, 70,
    0, 70, 120, 220, 45, 110, 160, 240, 80, 180, 150, 200, 100, 255, 180, 120,
    0, 30, 90, 220, 50, 50, 140, 235, 85, 90, 180, 245, 100, 140, 200, 250,
    0, 40, 100, 220, 50, 70, 150, 235, 85, 130, 180, 230, 100, 200, 190, 180,
    0, 45, 95, 210, 45, 70, 140, 225, 78, 140, 165, 210, 100, 230, 170, 120,
    0, 70, 50, 140, 35, 140, 60, 110, 65, 230, 90, 70, 88, 255, 150, 70, 100, 255, 180, 80,
    0, 90, 40, 110, 28, 180, 50, 70, 55, 255, 80, 40, 80, 255, 140, 40, 100, 255, 190, 70,
    0, 18, 10, 48, 40, 40, 16, 80, 70, 90, 24, 80, 88, 150, 40, 50, 100, 120, 30, 40,
    0, 8, 6, 38, 50, 14, 8, 50, 80, 28, 10, 48, 100, 36, 12, 40
};

static void SamplePal(int id, float yfrac, int& r, int& g, int& b)
{
    int base = PAL_OFF[id] * 4;
    int n = PAL_LEN[id];
    float y100 = yfrac * 100.0f;
    int i;
    if (y100 <= (float)PAL[base])
    {
        r = PAL[base + 1];
        g = PAL[base + 2];
        b = PAL[base + 3];
        return;
    }
    for (i = 0; i < n - 1; i++)
    {
        float a = (float)PAL[base + i * 4];
        float bstop = (float)PAL[base + (i + 1) * 4];
        if (y100 <= bstop)
        {
            float u = 0.0f;
            if (bstop != a)
            {
                u = (y100 - a) / (bstop - a);
            }
            r = (int)(PAL[base + i * 4 + 1] + (PAL[base + (i + 1) * 4 + 1] - PAL[base + i * 4 + 1]) * u);
            g = (int)(PAL[base + i * 4 + 2] + (PAL[base + (i + 1) * 4 + 2] - PAL[base + i * 4 + 2]) * u);
            b = (int)(PAL[base + i * 4 + 3] + (PAL[base + (i + 1) * 4 + 3] - PAL[base + i * 4 + 3]) * u);
            return;
        }
    }
    r = PAL[base + (n - 1) * 4 + 1];
    g = PAL[base + (n - 1) * 4 + 2];
    b = PAL[base + (n - 1) * 4 + 3];
}

static void MixPal(int a, int pal_b, float u, float yfrac, int& r, int& g, int& b)
{
    int r0;
    int g0;
    int b0;
    int r1;
    int g1;
    int b1;
    if (u < 0.0f)
    {
        u = 0.0f;
    }
    if (u > 1.0f)
    {
        u = 1.0f;
    }
    SamplePal(a, yfrac, r0, g0, b0);
    SamplePal(pal_b, yfrac, r1, g1, b1);
    r = (int)(r0 + (r1 - r0) * u);
    g = (int)(g0 + (g1 - g0) * u);
    b = (int)(b0 + (b1 - b0) * u);
}

static void SkyRgb(float elev, int morning, int y, int& r, int& g, int& b)
{
    float yfrac = 1.0f;
    int i;
    static const float MORN_E[6] = {-16.0f, -8.0f, -3.2f, 0.6f, 8.0f, 26.0f};
    static const int MORN_P[6] = {0, 1, 2, 3, 4, 5};
    static const float EVE_E[8] = {-16.0f, -8.0f, -2.5f, 1.2f, 3.5f, 7.0f, 14.0f, 26.0f};
    static const int EVE_P[8] = {0, 11, 10, 9, 8, 7, 6, 5};
    if (y < 25)
    {
        yfrac = (float)y / 25.0f;
    }
    if (morning)
    {
        if (elev <= MORN_E[0])
        {
            SamplePal(MORN_P[0], yfrac, r, g, b);
            return;
        }
        if (elev >= MORN_E[5])
        {
            SamplePal(MORN_P[5], yfrac, r, g, b);
            return;
        }
        for (i = 0; i < 5; i++)
        {
            if (elev <= MORN_E[i + 1])
            {
                float u = (elev - MORN_E[i]) / (MORN_E[i + 1] - MORN_E[i]);
                MixPal(MORN_P[i], MORN_P[i + 1], u, yfrac, r, g, b);
                return;
            }
        }
        SamplePal(MORN_P[5], yfrac, r, g, b);
        return;
    }
    if (elev <= EVE_E[0])
    {
        SamplePal(EVE_P[0], yfrac, r, g, b);
        return;
    }
    if (elev >= EVE_E[7])
    {
        SamplePal(EVE_P[7], yfrac, r, g, b);
        return;
    }
    for (i = 0; i < 7; i++)
    {
        if (elev <= EVE_E[i + 1])
        {
            float u = (elev - EVE_E[i]) / (EVE_E[i + 1] - EVE_E[i]);
            MixPal(EVE_P[i], EVE_P[i + 1], u, yfrac, r, g, b);
            return;
        }
    }
    SamplePal(EVE_P[7], yfrac, r, g, b);
}

// 15 colours * rgb, then window_glow. Order matches the mockup roles.
static const int GROUND[6][46] = {
    {28, 52, 26, 20, 40, 20, 14, 30, 16, 42, 32, 20, 32, 24, 16, 52, 40, 24, 16, 44, 22, 28, 64, 30, 10, 28, 16, 52, 34, 20, 80, 32, 24, 110, 42, 40, 110, 88, 68, 62, 36, 22, 255, 190, 60, 1},
    {30, 50, 20, 24, 40, 16, 16, 30, 14, 46, 32, 18, 34, 22, 14, 58, 40, 22, 18, 46, 20, 32, 64, 24, 12, 30, 16, 56, 34, 18, 90, 36, 26, 120, 44, 38, 120, 90, 68, 64, 36, 20, 255, 175, 60, 1},
    {50, 70, 20, 40, 58, 16, 30, 46, 14, 70, 42, 22, 54, 32, 16, 90, 58, 28, 30, 70, 22, 60, 100, 28, 18, 44, 16, 70, 40, 20, 140, 50, 32, 180, 55, 40, 200, 140, 90, 90, 48, 24, 80, 50, 40, 0},
    {46, 130, 36, 32, 100, 28, 22, 78, 22, 90, 64, 32, 70, 48, 24, 150, 114, 58, 28, 120, 36, 70, 170, 50, 16, 80, 28, 92, 58, 28, 160, 60, 40, 180, 48, 40, 230, 210, 170, 110, 64, 30, 90, 160, 210, 0},
    {70, 80, 18, 54, 62, 14, 40, 48, 12, 90, 50, 22, 70, 38, 16, 140, 80, 32, 50, 80, 18, 90, 110, 24, 30, 50, 14, 80, 42, 18, 160, 50, 28, 200, 60, 32, 220, 140, 80, 100, 48, 22, 60, 30, 24, 0},
    {32, 52, 20, 24, 42, 16, 16, 32, 14, 48, 32, 18, 36, 24, 14, 70, 46, 22, 18, 46, 18, 34, 64, 24, 12, 30, 14, 58, 34, 18, 100, 36, 24, 130, 44, 36, 120, 88, 64, 68, 36, 18, 255, 180, 55, 1}
};

static int g_light[46];

static void LerpGround(int a, int b, float u)
{
    int i;
    if (u < 0.0f)
    {
        u = 0.0f;
    }
    if (u > 1.0f)
    {
        u = 1.0f;
    }
    for (i = 0; i < 45; i++)
    {
        g_light[i] = (int)(GROUND[a][i] + (GROUND[b][i] - GROUND[a][i]) * u);
    }
    if (u < 0.5f)
    {
        g_light[45] = GROUND[a][45];
    }
    else
    {
        g_light[45] = GROUND[b][45];
    }
}

static void GroundAt(float elev, int morning)
{
    int i;
    if (morning)
    {
        static const float MORN_E[4] = {-12.0f, -3.5f, 1.0f, 14.0f};
        static const int MORN_P[4] = {0, 1, 2, 3};
        if (elev <= MORN_E[0])
        {
            LerpGround(MORN_P[0], MORN_P[0], 0.0f);
            return;
        }
        if (elev >= MORN_E[3])
        {
            LerpGround(MORN_P[3], MORN_P[3], 0.0f);
            return;
        }
        for (i = 0; i < 3; i++)
        {
            if (elev <= MORN_E[i + 1])
            {
                float u = (elev - MORN_E[i]) / (MORN_E[i + 1] - MORN_E[i]);
                LerpGround(MORN_P[i], MORN_P[i + 1], u);
                return;
            }
        }
        return;
    }
    {
        static const float EVE_E[4] = {-12.0f, -2.5f, 1.2f, 14.0f};
        static const int EVE_P[4] = {0, 5, 4, 3};
        if (elev <= EVE_E[0])
        {
            LerpGround(EVE_P[0], EVE_P[0], 0.0f);
            return;
        }
        if (elev >= EVE_E[3])
        {
            LerpGround(EVE_P[3], EVE_P[3], 0.0f);
            return;
        }
        for (i = 0; i < 3; i++)
        {
            if (elev <= EVE_E[i + 1])
            {
                float u = (elev - EVE_E[i]) / (EVE_E[i + 1] - EVE_E[i]);
                LerpGround(EVE_P[i], EVE_P[i + 1], u);
                return;
            }
        }
    }
}

static void Put(int x, int y, int r, int g, int b)
{
    if (x < 0 || y < 0 || x >= PANEL || y >= PANEL)
    {
        return;
    }
    g_r[y][x] = Clamp255(r);
    g_g[y][x] = Clamp255(g);
    g_b[y][x] = Clamp255(b);
}

static int InClock(int x, int y)
{
    if (y < 0 || y > 6)
    {
        return 0;
    }
    if (x < 5 || x > 25)
    {
        return 0;
    }
    return 1;
}

static void AddGlow(float cx, float cy, float rad, int cr, int cg, int cb, float strength)
{
    int x0;
    int x1;
    int y0;
    int y1;
    int x;
    int y;
    if (strength <= 0.02f || rad <= 0.5f)
    {
        return;
    }
    x0 = (int)(cx - rad) - 1;
    x1 = (int)(cx + rad) + 1;
    y0 = (int)(cy - rad) - 1;
    y1 = (int)(cy + rad) + 1;
    if (x0 < 0)
    {
        x0 = 0;
    }
    if (y0 < 0)
    {
        y0 = 0;
    }
    if (x1 > 31)
    {
        x1 = 31;
    }
    if (y1 > 25)
    {
        y1 = 25;
    }
    for (y = y0; y <= y1; y++)
    {
        for (x = x0; x <= x1; x++)
        {
            float dx;
            float dy;
            float d;
            float t;
            if (InClock(x, y))
            {
                continue;
            }
            dx = (float)x - cx;
            dy = (float)y - cy;
            d = Sqrtf(dx * dx + dy * dy);
            if (d > rad)
            {
                continue;
            }
            t = 1.0f - d / rad;
            t = t * Sqrtf(t);
            t = t * strength;
            if (t <= 0.02f)
            {
                continue;
            }
            Put(x, y, (int)(g_r[y][x] + cr * t), (int)(g_g[y][x] + cg * t), (int)(g_b[y][x] + cb * t));
        }
    }
}

static void Disc(float cx, float cy, float rad, int cr, int cg, int cb, float fade)
{
    int x0 = (int)(cx - rad - 1.0f);
    int x1 = (int)(cx + rad + 1.0f);
    int y0 = (int)(cy - rad - 1.0f);
    int y1 = (int)(cy + rad + 1.0f);
    int x;
    int y;
    if (x0 < 0)
    {
        x0 = 0;
    }
    if (y0 < 0)
    {
        y0 = 0;
    }
    if (x1 > 31)
    {
        x1 = 31;
    }
    if (y1 > 31)
    {
        y1 = 31;
    }
    for (y = y0; y <= y1; y++)
    {
        for (x = x0; x <= x1; x++)
        {
            float d;
            float t;
            if (InClock(x, y))
            {
                continue;
            }
            d = Sqrtf(((float)x - cx) * ((float)x - cx) + ((float)y - cy) * ((float)y - cy));
            if (d <= rad)
            {
                t = fade;
            }
            else if (d <= rad + 0.65f)
            {
                t = (1.0f - (d - rad) / 0.65f) * 0.7f * fade;
            }
            else
            {
                continue;
            }
            Put(x, y,
                (int)(g_r[y][x] + (cr - g_r[y][x]) * t),
                (int)(g_g[y][x] + (cg - g_g[y][x]) * t),
                (int)(g_b[y][x] + (cb - g_b[y][x]) * t));
        }
    }
}

// Field stars: fixed J2000 RA/Dec in degrees. They are not painted on a fixed
// pixel; local sidereal time (inside Horizontal) swings them east to west.
static const int FIELD_N = 24;
static const int FIELD_RA[24] = {15, 48, 72, 95, 118, 142, 168, 205, 228, 252, 275, 305, 332, 350, 40, 88, 130, 210, 248, 290, 20, 160, 300, 70};
static const int FIELD_DEC[24] = {18, -8, 28, -22, 8, -35, -48, -42, 12, -18, -55, 5, -30, 22, -12, -40, 15, -28, -8, -50, -70, -15, 25, -65};
static const int FIELD_B[24] = {420, 320, 480, 280, 360, 520, 240, 340, 430, 300, 380, 460, 260, 350, 310, 400, 250, 370, 500, 290, 340, 450, 300, 390};
static const int FIELD_TINT[24] = {1, 0, 0, 1, 0, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 1, 0};

// Southern Cross, then the Pointers. Real positions; drawn a bit larger than
// the squashed panel scale so the cross stays a cross. Order: Acrux, Mimosa,
// Gacrux, Delta, Epsilon, Alpha Cen, Beta Cen.
static const int CRUX_N = 7;
static const float CRUX_RA[7] = {186.65f, 191.93f, 187.79f, 183.79f, 185.34f, 219.90f, 210.96f};
static const float CRUX_DEC[7] = {-63.10f, -59.69f, -57.11f, -58.75f, -60.40f, -60.83f, -60.37f};
static const int CRUX_R[7] = {210, 200, 255, 215, 255, 255, 205};
static const int CRUX_G[7] = {230, 225, 165, 235, 205, 242, 228};
static const int CRUX_B[7] = {255, 255, 130, 255, 155, 215, 255};
static const int CRUX_BRI[7] = {1000, 960, 1000, 900, 720, 880, 860};

static float g_star_time = 0.0f;

static float DeltaAz(float a, float b)
{
    float d = a - b;
    while (d > 180.0f)
    {
        d = d - 360.0f;
    }
    while (d < -180.0f)
    {
        d = d + 360.0f;
    }
    return d;
}

static float StarAmp(float t, float off)
{
    float wob = Sin(t * 1.15f + off) * 0.72f + Sin(t * 0.43f + off * 1.8f) * 0.28f;
    float amp = 0.85f + 0.15f * wob;
    if (amp < 0.70f)
    {
        amp = 0.70f;
    }
    if (amp > 1.0f)
    {
        amp = 1.0f;
    }
    return amp;
}

static void PaintStar(int x, int y, int r, int g, int b, float bri, float tint, int shift)
{
    int bg;
    if (x < 0 || y < 0 || x >= PANEL || y >= GROUND_Y)
    {
        return;
    }
    if (InClock(x, y))
    {
        return;
    }
    bg = Luma(g_r[y][x], g_g[y][x], g_b[y][x]);
    if (bg > 90)
    {
        return;
    }
    if (shift)
    {
        r = r - (int)(tint * 26.0f);
        b = b + (int)(tint * 30.0f);
        g = g - (int)(tint * 6.0f);
    }
    r = Clamp255(r);
    g = Clamp255(g);
    b = Clamp255(b);
    Put(x, y,
        (int)(g_r[y][x] + ((float)r - g_r[y][x]) * bri),
        (int)(g_g[y][x] + ((float)g - g_g[y][x]) * bri),
        (int)(g_b[y][x] + ((float)b - g_b[y][x]) * bri));
}

static const int CLOUD_A_N = 15;
static const int CLOUD_A_X[15] = {1, 2, 3, 0, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5};
static const int CLOUD_A_Y[15] = {0, 0, 0, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2};
static const int CLOUD_A_T[15] = {1, 1, 0, 0, 1, 1, 0, 0, -1, -1, 0, 0, 0, -1, -1};
static const int CLOUD_B_N = 8;
static const int CLOUD_B_X[8] = {1, 2, 0, 1, 2, 3, 1, 2};
static const int CLOUD_B_Y[8] = {0, 0, 1, 1, 1, 1, 2, 2};
static const int CLOUD_B_T[8] = {1, 0, 0, 1, 0, -1, -1, -1};

static const int LEAF_N = 31;
static const int LEAF_X[31] = {2, 3, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5, 6, 1, 2, 3, 4, 5, 0, 1, 2, 3, 4, 5, 6, 1, 2, 3, 4, 5};
static const int LEAF_Y[31] = {18, 18, 19, 19, 19, 19, 19, 20, 20, 20, 20, 20, 20, 20, 21, 21, 21, 21, 21, 22, 22, 22, 22, 22, 22, 22, 23, 23, 23, 23, 23};
static const int LEAF_K[31] = {1, 1, 1, 0, 0, 1, 0, 1, 0, 0, 0, 0, 0, 1, 2, 1, 0, 0, 2, 2, 2, 0, 0, 0, 2, 2, 2, 0, 0, 0, 2};
static const int TRUNK_N = 4;
static const int TRUNK_X[4] = {3, 4, 3, 4};
static const int TRUNK_Y[4] = {24, 24, 25, 25};
static const int CHIMNEY_N = 4;
static const int CHIMNEY_X[4] = {14, 15, 14, 15};
static const int CHIMNEY_Y[4] = {16, 16, 17, 17};
static const int ROOF_N = 17;
static const int ROOF_X[17] = {11, 12, 13, 10, 11, 12, 13, 14, 15, 9, 10, 11, 12, 13, 14, 15, 16};
static const int ROOF_Y[17] = {17, 17, 17, 18, 18, 18, 18, 18, 18, 19, 19, 19, 19, 19, 19, 19, 19};
static const int WALL_N = 38;
static const int WALL_X[38] = {9, 10, 11, 12, 13, 14, 15, 16, 9, 10, 11, 12, 13, 14, 15, 16, 9, 10, 13, 16, 9, 10, 13, 16, 9, 10, 11, 12, 13, 16, 9, 10, 11, 12, 13, 14, 15, 16};
static const int WALL_Y[38] = {20, 20, 20, 20, 20, 20, 20, 20, 21, 21, 21, 21, 21, 21, 21, 21, 22, 22, 22, 22, 23, 23, 23, 23, 24, 24, 24, 24, 24, 24, 25, 25, 25, 25, 25, 25, 25, 25};
static const int WINDOW_N = 4;
static const int WINDOW_X[4] = {11, 12, 11, 12};
static const int WINDOW_Y[4] = {22, 22, 23, 23};
static const int DOOR_N = 4;
static const int DOOR_X[4] = {14, 15, 14, 15};
static const int DOOR_Y[4] = {23, 23, 24, 24};
static const int PATH_N = 12;
static const int PATH_X[12] = {14, 15, 15, 16, 16, 17, 17, 18, 18, 19, 19, 20};
static const int PATH_Y[12] = {26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31};

// 3x5 glyphs. Bit 2 is the left column. Colon is 1px (index 10).
static const int GLY_W[11] = {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1};
static const int GLY[11][5] = {
    {7, 5, 5, 5, 7},
    {2, 2, 2, 2, 2},
    {7, 1, 7, 4, 7},
    {7, 1, 7, 1, 7},
    {5, 5, 7, 1, 1},
    {7, 4, 7, 1, 7},
    {7, 4, 7, 5, 7},
    {7, 1, 1, 1, 1},
    {7, 5, 7, 5, 7},
    {7, 5, 7, 1, 7},
    {0, 1, 0, 1, 0}
};

static int Hash(int x, int y)
{
    return (x * 37 + y * 91 + x * y * 13) & 255;
}

static int OnPath(int x, int y)
{
    int i;
    for (i = 0; i < PATH_N; i++)
    {
        if (PATH_X[i] == x && PATH_Y[i] == y)
        {
            return 1;
        }
    }
    return 0;
}

static void DrawMoon(float mx, float my, float sx, float sy, float frac, float fade)
{
    float rad = 2.15f;
    float lx = sx - mx;
    float ly = sy - my;
    float len = Sqrtf(lx * lx + ly * ly);
    float cos_inc = frac * 2.0f - 1.0f;
    int x0;
    int x1;
    int y0;
    int y1;
    int x;
    int y;
    if (len < 0.001f)
    {
        len = 1.0f;
    }
    lx = lx / len;
    ly = ly / len;
    x0 = (int)(mx - rad - 1.0f);
    x1 = (int)(mx + rad + 1.0f);
    y0 = (int)(my - rad - 1.0f);
    y1 = (int)(my + rad + 1.0f);
    if (x0 < 0)
    {
        x0 = 0;
    }
    if (y0 < 0)
    {
        y0 = 0;
    }
    if (x1 > 31)
    {
        x1 = 31;
    }
    if (y1 > 25)
    {
        y1 = 25;
    }
    for (y = y0; y <= y1; y++)
    {
        for (x = x0; x <= x1; x++)
        {
            float dx = (float)x - mx;
            float dy = (float)y - my;
            float dist = Sqrtf(dx * dx + dy * dy);
            float along;
            float across;
            float na;
            float nc;
            float edge;
            int cr;
            int cg;
            int cb;
            float t;
            if (InClock(x, y) || dist > rad + 0.55f)
            {
                continue;
            }
            along = dx * lx + dy * ly;
            across = dx * (-ly) + dy * lx;
            na = along / rad;
            nc = across / rad;
            if (nc < -1.0f)
            {
                nc = -1.0f;
            }
            if (nc > 1.0f)
            {
                nc = 1.0f;
            }
            edge = Sqrtf(1.0f - nc * nc);
            if (na >= -cos_inc * edge)
            {
                cr = 238;
                cg = 238;
                cb = 220;
            }
            else
            {
                cr = 36;
                cg = 40;
                cb = 58;
            }
            if (dist <= rad)
            {
                t = fade;
            }
            else
            {
                t = fade * (1.0f - (dist - rad) / 0.55f) * 0.55f;
            }
            if (t < 0.0f)
            {
                t = 0.0f;
            }
            Put(x, y,
                (int)(g_r[y][x] + (cr - g_r[y][x]) * t),
                (int)(g_g[y][x] + (cg - g_g[y][x]) * t),
                (int)(g_b[y][x] + (cb - g_b[y][x]) * t));
        }
    }
}

static void DrawCloud(int which, float ox, float oy, int hr, int hg, int hb, int br, int bg, int bb, int sr, int sg, int sb, float vis, float sunx, float suny, int sun_on)
{
    int n = CLOUD_B_N;
    int i;
    if (which == 0)
    {
        n = CLOUD_A_N;
    }
    for (i = 0; i < n; i++)
    {
        int dx;
        int dy;
        int tone;
        int x;
        int y;
        int cr;
        int cg;
        int cb;
        if (which == 0)
        {
            dx = CLOUD_A_X[i];
            dy = CLOUD_A_Y[i];
            tone = CLOUD_A_T[i];
        }
        else
        {
            dx = CLOUD_B_X[i];
            dy = CLOUD_B_Y[i];
            tone = CLOUD_B_T[i];
        }
        x = (int)(ox + (float)dx + 0.5f);
        y = (int)(oy + (float)dy + 0.5f);
        if (x < 0 || y < 0 || x >= PANEL || y >= PANEL)
        {
            continue;
        }
        if (InClock(x, y) || y >= GROUND_Y)
        {
            continue;
        }
        if (sun_on)
        {
            float ddx = (float)x - sunx;
            float ddy = (float)y - suny;
            if (ddx * ddx + ddy * ddy < 2.56f)
            {
                continue;
            }
        }
        if (tone > 0)
        {
            cr = hr;
            cg = hg;
            cb = hb;
        }
        else if (tone < 0)
        {
            cr = sr;
            cg = sg;
            cb = sb;
        }
        else
        {
            cr = br;
            cg = bg;
            cb = bb;
        }
        Put(x, y,
            (int)(g_r[y][x] + (cr - g_r[y][x]) * vis),
            (int)(g_g[y][x] + (cg - g_g[y][x]) * vis),
            (int)(g_b[y][x] + (cb - g_b[y][x]) * vis));
    }
}

static void DrawBird(int x, int y, int frame, int cr, int cg, int cb, float sunx, float suny, int sun_on)
{
    int dx[3];
    int dy[3];
    int i;
    if (frame < 0)
    {
        frame = 0;
    }
    frame = frame % 4;
    if (frame == 0)
    {
        dx[0] = 0; dy[0] = 0;
        dx[1] = 1; dy[1] = 1;
        dx[2] = 2; dy[2] = 0;
    }
    else if (frame == 2)
    {
        dx[0] = 0; dy[0] = 2;
        dx[1] = 1; dy[1] = 1;
        dx[2] = 2; dy[2] = 2;
    }
    else
    {
        dx[0] = 0; dy[0] = 1;
        dx[1] = 1; dy[1] = 1;
        dx[2] = 2; dy[2] = 1;
    }
    for (i = 0; i < 3; i++)
    {
        int px = x + dx[i];
        int py = y + dy[i];
        float ddx;
        float ddy;
        if (px < 0 || py < 0 || px >= PANEL || py >= PANEL)
        {
            continue;
        }
        if (InClock(px, py) || py >= GROUND_Y)
        {
            continue;
        }
        if (sun_on)
        {
            ddx = (float)px - sunx;
            ddy = (float)py - suny;
            if (ddx * ddx + ddy * ddy < 4.8f)
            {
                continue;
            }
        }
        Put(px, py, cr, cg, cb);
    }
}

static int g_on[3];
static float g_x[3];
static float g_y[3];
static float g_vx[3];
static float g_vy[3];
static float g_bob[3];
static float g_turn[3];
static float g_wait = 0.4f;
static unsigned int g_rng = 1u;
static int g_bird_ready = 0;

static int BirdRand(int n)
{
    g_rng = g_rng * 1103515245u + 12345u;
    if (n <= 1)
    {
        return 0;
    }
    return (int)((g_rng >> 16) % (unsigned int)n);
}

static void ClearBirds()
{
    int i;
    for (i = 0; i < 3; i++)
    {
        g_on[i] = 0;
    }
}

static int BirdsFlying()
{
    int i;
    for (i = 0; i < 3; i++)
    {
        if (g_on[i])
        {
            return 1;
        }
    }
    return 0;
}

static void SpawnFlock()
{
    int roll = BirdRand(10);
    int n = 1;
    int right;
    float speed;
    float base_y;
    int i;
    if (roll >= 6)
    {
        n = 2;
    }
    if (roll >= 9)
    {
        n = 3;
    }
    right = BirdRand(2);
    speed = 5.2f + (float)BirdRand(36) / 10.0f;
    base_y = 9.0f + (float)BirdRand(5);
    ClearBirds();
    for (i = 0; i < n; i++)
    {
        float sp = speed * (0.84f + (float)i * 0.1f);
        g_on[i] = 1;
        if (right)
        {
            g_vx[i] = sp;
            g_x[i] = -4.0f - (float)i * 5.0f;
        }
        else
        {
            g_vx[i] = -sp;
            g_x[i] = 35.0f + (float)i * 5.0f;
        }
        g_y[i] = base_y + (float)(BirdRand(5) - 2) * 0.6f;
        g_vy[i] = ((float)BirdRand(9) - 4.0f) * 0.4f;
        g_bob[i] = (float)BirdRand(16) * 0.4f;
        g_turn[i] = 0.25f + (float)BirdRand(8) / 10.0f;
    }
}

static void TickBirds(float dt, int daytime)
{
    int i;
    if (dt < 0.0f)
    {
        dt = 0.0f;
    }
    if (!daytime)
    {
        ClearBirds();
        g_wait = 1.2f;
        return;
    }
    for (i = 0; i < 3; i++)
    {
        float sp;
        if (!g_on[i])
        {
            continue;
        }
        g_turn[i] = g_turn[i] - dt;
        if (g_turn[i] <= 0.0f)
        {
            g_vy[i] = ((float)BirdRand(13) - 6.0f) * 0.5f;
            sp = g_vx[i];
            if (sp < 0.0f)
            {
                sp = -sp;
            }
            sp = sp * (0.86f + (float)BirdRand(28) / 100.0f);
            if (sp < 4.4f)
            {
                sp = 4.4f;
            }
            if (sp > 10.5f)
            {
                sp = 10.5f;
            }
            if (g_vx[i] < 0.0f)
            {
                g_vx[i] = -sp;
            }
            else
            {
                g_vx[i] = sp;
            }
            g_turn[i] = 0.35f + (float)BirdRand(14) / 10.0f;
        }
        g_x[i] = g_x[i] + g_vx[i] * dt;
        g_y[i] = g_y[i] + g_vy[i] * dt;
        g_bob[i] = g_bob[i] + dt * 7.0f;
        if (g_y[i] < 8.0f)
        {
            g_y[i] = 8.0f;
            if (g_vy[i] < 0.0f)
            {
                g_vy[i] = -g_vy[i];
            }
        }
        if (g_y[i] > 16.0f)
        {
            g_y[i] = 16.0f;
            if (g_vy[i] > 0.0f)
            {
                g_vy[i] = -g_vy[i];
            }
        }
        if (g_x[i] < -10.0f || g_x[i] > 42.0f)
        {
            g_on[i] = 0;
        }
    }
    if (!BirdsFlying())
    {
        g_wait = g_wait - dt;
        if (g_wait <= 0.0f)
        {
            SpawnFlock();
            g_wait = 6.0f + (float)BirdRand(9);
        }
    }
}

static void AdvanceBirds(float dt, int daytime)
{
    float left = dt;
    if (left > 1.0f)
    {
        left = 1.0f;
    }
    while (left > 0.0001f)
    {
        float step = left;
        if (step > 0.05f)
        {
            step = 0.05f;
        }
        TickBirds(step, daytime);
        left = left - step;
    }
}

static void DigitInk(float elev, int br, int bgc, int bb, int& r, int& g, int& b, int& shadow, int& sr, int& sg, int& sb)
{
    int bl = Luma(br, bgc, bb);
    int guard = 0;
    float day;
    float cap;
    int mx;
    int il;
    r = 255 - br;
    g = 255 - bgc;
    b = 255 - bb;
    while (guard < 6)
    {
        int diff;
        il = Luma(r, g, b);
        diff = il - bl;
        if (diff < 0)
        {
            diff = -diff;
        }
        if (diff >= 105)
        {
            break;
        }
        if (bl >= 128)
        {
            r = r * 70 / 100;
            g = g * 70 / 100;
            b = b * 70 / 100;
        }
        else
        {
            r = r + (255 - r) * 42 / 100;
            g = g + (255 - g) * 42 / 100;
            b = b + (255 - b) * 42 / 100;
        }
        guard = guard + 1;
    }
    day = (elev + 12.0f) / 16.0f;
    if (day < 0.0f)
    {
        day = 0.0f;
    }
    if (day > 1.0f)
    {
        day = 1.0f;
    }
    day = day * day * (3.0f - 2.0f * day);
    cap = 108.0f + day * 147.0f;
    mx = r;
    if (g > mx)
    {
        mx = g;
    }
    if (b > mx)
    {
        mx = b;
    }
    if (mx > (int)cap && mx > 0)
    {
        r = (int)((float)r * cap / (float)mx);
        g = (int)((float)g * cap / (float)mx);
        b = (int)((float)b * cap / (float)mx);
    }
    r = Clamp255(r);
    g = Clamp255(g);
    b = Clamp255(b);
    il = Luma(r, g, b);
    sr = br / 5;
    sg = bgc / 5;
    sb = bb / 5;
    shadow = 0;
    if (il > 160 && bl > 75)
    {
        shadow = 1;
    }
}

static void DrawDigits(int hour, int minute, float elev)
{
    int glyphs[5];
    int widths[5];
    int sr = 0;
    int sg = 0;
    int sb = 0;
    int sn = 0;
    int x;
    int y;
    int ir;
    int ig;
    int ib;
    int shadow;
    int shr;
    int shg;
    int shb;
    int cursor;
    int i;
    glyphs[0] = hour / 10;
    glyphs[1] = hour % 10;
    glyphs[2] = 10;
    glyphs[3] = minute / 10;
    glyphs[4] = minute % 10;
    if (glyphs[0] < 0)
    {
        glyphs[0] = 0;
    }
    if (glyphs[0] > 9)
    {
        glyphs[0] = 9;
    }
    for (i = 0; i < 5; i++)
    {
        widths[i] = GLY_W[glyphs[i]];
    }
    for (y = 1; y <= 5; y++)
    {
        for (x = 7; x <= 23; x++)
        {
            sr = sr + g_r[y][x];
            sg = sg + g_g[y][x];
            sb = sb + g_b[y][x];
            sn = sn + 1;
        }
    }
    if (sn < 1)
    {
        sn = 1;
    }
    DigitInk(elev, sr / sn, sg / sn, sb / sn, ir, ig, ib, shadow, shr, shg, shb);
    cursor = 7;
    if (shadow)
    {
        int cx = cursor;
        for (i = 0; i < 5; i++)
        {
            int row;
            int w = widths[i];
            for (row = 0; row < 5; row++)
            {
                int col;
                for (col = 0; col < w; col++)
                {
                    int bit = w - 1 - col;
                    if ((GLY[glyphs[i]][row] >> bit) & 1)
                    {
                        Put(cx + col + 1, 1 + row + 1, shr, shg, shb);
                    }
                }
            }
            cx = cx + w + 1;
        }
    }
    cursor = 7;
    for (i = 0; i < 5; i++)
    {
        int row;
        int w = widths[i];
        for (row = 0; row < 5; row++)
        {
            int col;
            for (col = 0; col < w; col++)
            {
                int bit = w - 1 - col;
                if ((GLY[glyphs[i]][row] >> bit) & 1)
                {
                    Put(cursor + col, 1 + row, ir, ig, ib);
                }
            }
        }
        cursor = cursor + w + 1;
    }
}

void DrawSky(Canvas* canvas, int year, int month, int day, int hour, int minute, int second, int millis, float dt)
{
    float sun_elev;
    float sun_az;
    float moon_elev;
    float moon_az;
    float moon_frac;
    float sunx;
    float suny;
    float moonx;
    float moony;
    float tmin;
    float twinkle_t;
    int morning;
    int y;
    int x;
    int i;
    if (millis < 0)
    {
        millis = 0;
    }
    if (millis > 999)
    {
        millis = 999;
    }
    SunAndMoon(year, month, day, hour, minute, second, sun_elev, sun_az, moon_elev, moon_az, moon_frac);
    morning = 1;
    if (sun_az >= 180.0f)
    {
        morning = 0;
    }
    SkyToPanel(sun_az, sun_elev, sunx, suny);
    SkyToPanel(moon_az, moon_elev, moonx, moony);
    tmin = (float)(hour * 60 + minute) + (float)second / 60.0f + (float)millis / 60000.0f;
    twinkle_t = g_star_time + (float)millis / 1000.0f;
    if (dt > 0.0f)
    {
        g_star_time = g_star_time + dt;
        if (g_star_time > 10000.0f)
        {
            g_star_time = g_star_time - 10000.0f;
        }
    }

    for (y = 0; y < PANEL; y++)
    {
        int cr;
        int cg;
        int cb;
        SkyRgb(sun_elev, morning, y, cr, cg, cb);
        for (x = 0; x < PANEL; x++)
        {
            Put(x, y, cr, cg, cb);
        }
    }

    if (sun_elev > -16.0f)
    {
        int gr = 255;
        int gg = 170;
        int gb = 70;
        float strength = 0.4f;
        float rad = 8.0f;
        if (sun_elev < 0.0f)
        {
            float k = 1.0f + sun_elev / 16.0f;
            gr = 255;
            gg = 140;
            gb = 60;
            strength = 0.55f * k;
            rad = 8.0f + 4.0f * k;
        }
        else if (sun_elev < 8.0f)
        {
            gr = 255;
            gg = 170;
            gb = 70;
            strength = 0.85f;
            rad = 12.0f;
        }
        else if (sun_elev < 22.0f)
        {
            float u = (sun_elev - 8.0f) / 14.0f;
            gr = 255;
            gg = (int)(180.0f + 55.0f * u);
            gb = (int)(80.0f + 90.0f * u);
            strength = 0.62f - 0.32f * u;
            rad = 11.0f - 4.0f * u;
        }
        else
        {
            gr = 255;
            gg = 240;
            gb = 190;
            strength = 0.22f;
            rad = 4.2f;
        }
        AddGlow(sunx, suny, rad, gr, gg, gb, strength);
    }

    if (sun_elev < 2.0f)
    {
        float vis = 1.0f;
        float djd = JulianDay(year, month, day, hour, minute, second);
        float crux_el[7];
        float crux_az[7];
        float el_sum = 0.0f;
        float az_sum = 0.0f;
        float cx;
        float cy;
        int k;
        if (sun_elev > -7.0f)
        {
            vis = (2.0f - sun_elev) / 9.0f;
        }
        for (i = 0; i < FIELD_N; i++)
        {
            float el;
            float az;
            float sx;
            float sy;
            float amp = StarAmp(twinkle_t, (float)i * 0.73f);
            float tint = (amp - 0.85f) / 0.15f;
            float bri = ((float)FIELD_B[i] / 1000.0f) * amp * vis;
            Horizontal(djd, (float)FIELD_RA[i] * RAD, (float)FIELD_DEC[i] * RAD, el, az);
            if (el < 0.4f)
            {
                continue;
            }
            SkyToPanel(az, el, sx, sy);
            PaintStar((int)(sx + 0.5f), (int)(sy + 0.5f), 235, 240, 255, bri, tint, FIELD_TINT[i]);
        }
        for (k = 0; k < CRUX_N; k++)
        {
            Horizontal(djd, CRUX_RA[k] * RAD, CRUX_DEC[k] * RAD, crux_el[k], crux_az[k]);
        }
        for (k = 0; k < 4; k++)
        {
            el_sum = el_sum + crux_el[k];
            az_sum = az_sum + DeltaAz(crux_az[k], crux_az[0]);
        }
        SkyToPanel(Wrap360(crux_az[0] + az_sum / 4.0f), el_sum / 4.0f, cx, cy);
        for (k = 0; k < CRUX_N; k++)
        {
            float amp = StarAmp(twinkle_t, 2.0f + (float)k * 0.55f);
            float daz = DeltaAz(crux_az[k], crux_az[0] + az_sum / 4.0f);
            float del = crux_el[k] - el_sum / 4.0f;
            float px;
            float py;
            float bri;
            if (crux_el[k] < 0.4f)
            {
                continue;
            }
            // Degrees on the sky, scaled up so the cross is a few pixels wide.
            // Positive azimuth (toward west) is left, matching the sun.
            px = cx - daz * Cos(crux_el[k] * RAD) * 2.05f;
            py = cy - del * 2.05f;
            bri = ((float)CRUX_BRI[k] / 1000.0f) * amp * vis;
            if (k < 4 && bri < 0.82f * vis)
            {
                bri = 0.82f * vis;
            }
            PaintStar((int)(px + 0.5f), (int)(py + 0.5f), CRUX_R[k], CRUX_G[k], CRUX_B[k], bri, 0.0f, 0);
        }
    }

    if (moon_elev > -0.4f && moon_frac > 0.03f && sun_elev < 3.0f)
    {
        float fade = 1.0f;
        if (sun_elev > -6.0f)
        {
            fade = (3.0f - sun_elev) / 9.0f;
        }
        if (fade < 0.0f)
        {
            fade = 0.0f;
        }
        if (fade > 1.0f)
        {
            fade = 1.0f;
        }
        DrawMoon(moonx, moony, sunx, suny, moon_frac, fade);
    }

    if (sun_elev > -1.2f)
    {
        int cr = 255;
        int cg = 230;
        int cb = 140;
        float rad = 2.35f;
        int ix = (int)(sunx + 0.5f);
        int iy = (int)(suny + 0.5f);
        if (sun_elev < 6.0f)
        {
            cr = 255;
            cg = 220;
            cb = 120;
        }
        else if (sun_elev < 20.0f)
        {
            cr = 255;
            cg = 246;
            cb = 190;
        }
        else
        {
            cr = 255;
            cg = 255;
            cb = 230;
            rad = 2.05f;
        }
        Disc(sunx, suny, rad, cr, cg, cb, 1.0f);
        if (ix >= 0 && iy >= 0 && ix < PANEL && iy < PANEL && !InClock(ix, iy))
        {
            Put(ix, iy, 255, 255, 255);
        }
    }

    if (sun_elev > 0.4f)
    {
        float vis = 1.0f;
        float warm;
        int hr;
        int hg;
        int hb;
        int br;
        int bgc;
        int bb;
        int sr;
        int sg;
        int sb;
        float ox;
        float oy;
        int sun_on = 0;
        if (sun_elev < 8.0f)
        {
            vis = (sun_elev - 0.4f) / 7.6f;
        }
        warm = 0.0f;
        if (sun_elev < 12.0f)
        {
            warm = (12.0f - sun_elev) / 12.0f;
        }
        if (morning)
        {
            hr = (int)(255);
            hg = (int)(255 + (200 - 255) * warm);
            hb = (int)(255 + (160 - 255) * warm);
            br = (int)(230 + (255 - 230) * warm);
            bgc = (int)(240 + (130 - 240) * warm);
            bb = (int)(255 + (100 - 255) * warm);
            sr = (int)(160 + (200 - 160) * warm);
            sg = (int)(190 + (70 - 190) * warm);
            sb = (int)(230 + (70 - 230) * warm);
        }
        else
        {
            hr = (int)(255);
            hg = (int)(255 + (200 - 255) * warm);
            hb = (int)(255 + (130 - 255) * warm);
            br = (int)(230 + (255 - 230) * warm);
            bgc = (int)(240 + (120 - 240) * warm);
            bb = (int)(255 + (70 - 255) * warm);
            sr = (int)(160 + (180 - 160) * warm);
            sg = (int)(190 + (50 - 190) * warm);
            sb = (int)(230 + (40 - 230) * warm);
        }
        if (sun_elev > -1.0f)
        {
            sun_on = 1;
        }
        ox = tmin * (3.6f / 60.0f) + 10.0f;
        ox = ox - Floorf(ox / 48.0f) * 48.0f;
        ox = ox - 8.0f;
        DrawCloud(0, ox, 9.0f, hr, hg, hb, br, bgc, bb, sr, sg, sb, vis, sunx, suny, sun_on);
        oy = tmin * (2.7f / 60.0f) + 6.7f;
        oy = oy - Floorf(oy / 48.0f) * 48.0f;
        oy = oy - 8.0f;
        DrawCloud(1, oy, 13.0f, hr, hg, hb, br, bgc, bb, sr, sg, sb, vis, sunx, suny, sun_on);
    }

    {
        int daytime = 0;
        int bi;
        int cr = 20;
        int cg = 24;
        int cb = 40;
        int sun_on = 0;
        int warm_steps;
        if (sun_elev > 7.0f)
        {
            daytime = 1;
        }
        if (sun_elev > -1.0f)
        {
            sun_on = 1;
        }
        if (!morning && sun_elev < 16.0f)
        {
            cr = 60;
            cg = 20;
            cb = 30;
        }
        if (!g_bird_ready)
        {
            g_rng = (unsigned int)(10007 + hour * 97 + minute * 17 + second * 3 + millis);
            if (g_rng < 1u)
            {
                g_rng = 1u;
            }
            g_bird_ready = 1;
            warm_steps = 0;
            while (warm_steps < 48)
            {
                TickBirds(0.05f, daytime);
                warm_steps = warm_steps + 1;
            }
        }
        if (dt < 0.0f)
        {
            dt = 0.0f;
        }
        AdvanceBirds(dt, daytime);
        if (daytime)
        {
            for (bi = 0; bi < 3; bi++)
            {
                float by;
                int frame;
                if (!g_on[bi])
                {
                    continue;
                }
                by = g_y[bi] + Sin(g_bob[bi]) * 1.2f;
                frame = (int)(g_bob[bi] * 2.4f);
                if (frame < 0)
                {
                    frame = -frame;
                }
                DrawBird((int)g_x[bi], (int)by, frame, cr, cg, cb, sunx, suny, sun_on);
            }
        }
    }

    GroundAt(sun_elev, morning);
    for (y = GROUND_Y; y < PANEL; y++)
    {
        for (x = 0; x < PANEL; x++)
        {
            float depth = (float)(y - GROUND_Y) / 5.0f;
            int h = Hash(x, y);
            int cr;
            int cg;
            int cb;
            if (OnPath(x, y))
            {
                cr = g_light[15];
                cg = g_light[16];
                cb = g_light[17];
                if (((x + y) & 1) != 0)
                {
                    cr = cr * 85 / 100;
                    cg = cg * 85 / 100;
                    cb = cb * 85 / 100;
                }
                Put(x, y, cr, cg, cb);
                continue;
            }
            if (depth < 0.45f)
            {
                if (h < 70)
                {
                    cr = g_light[0];
                    cg = g_light[1];
                    cb = g_light[2];
                }
                else if (h < 170)
                {
                    cr = g_light[3];
                    cg = g_light[4];
                    cb = g_light[5];
                }
                else
                {
                    cr = g_light[6];
                    cg = g_light[7];
                    cb = g_light[8];
                }
            }
            else if (depth < 0.75f)
            {
                if (h < 120)
                {
                    cr = g_light[6];
                    cg = g_light[7];
                    cb = g_light[8];
                }
                else
                {
                    cr = g_light[9];
                    cg = g_light[10];
                    cb = g_light[11];
                }
            }
            else
            {
                if (h < 140)
                {
                    cr = g_light[9];
                    cg = g_light[10];
                    cb = g_light[11];
                }
                else
                {
                    cr = g_light[12];
                    cg = g_light[13];
                    cb = g_light[14];
                }
            }
            Put(x, y, cr, cg, cb);
        }
    }

    Put(18, 25, g_light[3], g_light[4], g_light[5]);
    Put(21, 25, g_light[3], g_light[4], g_light[5]);
    Put(24, 25, g_light[3], g_light[4], g_light[5]);
    Put(27, 25, g_light[3], g_light[4], g_light[5]);
    Put(30, 25, g_light[3], g_light[4], g_light[5]);
    Put(7, 25, g_light[3], g_light[4], g_light[5]);

    for (i = 0; i < LEAF_N; i++)
    {
        int cr = g_light[18];
        int cg = g_light[19];
        int cb = g_light[20];
        if (LEAF_K[i] == 1)
        {
            cr = g_light[21];
            cg = g_light[22];
            cb = g_light[23];
        }
        else if (LEAF_K[i] == 2)
        {
            cr = g_light[24];
            cg = g_light[25];
            cb = g_light[26];
        }
        Put(LEAF_X[i], LEAF_Y[i], cr, cg, cb);
    }
    for (i = 0; i < TRUNK_N; i++)
    {
        Put(TRUNK_X[i], TRUNK_Y[i], g_light[27], g_light[28], g_light[29]);
    }
    for (i = 0; i < CHIMNEY_N; i++)
    {
        int cr = g_light[30];
        int cg = g_light[31];
        int cb = g_light[32];
        if (CHIMNEY_Y[i] == 16)
        {
            cr = cr * 65 / 100;
            cg = cg * 65 / 100;
            cb = cb * 65 / 100;
        }
        Put(CHIMNEY_X[i], CHIMNEY_Y[i], cr, cg, cb);
    }
    for (i = 0; i < ROOF_N; i++)
    {
        int cr = g_light[33];
        int cg = g_light[34];
        int cb = g_light[35];
        int rx = ROOF_X[i];
        int ry = ROOF_Y[i];
        if (ry == 17 || (ry == 18 && rx >= 11 && rx <= 13))
        {
            cr = Clamp255(cr * 115 / 100);
            cg = Clamp255(cg * 115 / 100);
            cb = Clamp255(cb * 115 / 100);
        }
        Put(rx, ry, cr, cg, cb);
    }
    for (i = 0; i < WALL_N; i++)
    {
        int cr = g_light[36];
        int cg = g_light[37];
        int cb = g_light[38];
        int wx = WALL_X[i];
        int wy = WALL_Y[i];
        if (wx == 9)
        {
            cr = cr * 82 / 100;
            cg = cg * 82 / 100;
            cb = cb * 82 / 100;
        }
        else if (wy == 20)
        {
            cr = Clamp255(cr * 108 / 100);
            cg = Clamp255(cg * 108 / 100);
            cb = Clamp255(cb * 108 / 100);
        }
        Put(wx, wy, cr, cg, cb);
    }
    for (i = 0; i < DOOR_N; i++)
    {
        int cr = g_light[39];
        int cg = g_light[40];
        int cb = g_light[41];
        if (DOOR_X[i] == 14 && DOOR_Y[i] == 24)
        {
            cr = Clamp255(cr * 135 / 100);
            cg = Clamp255(cg * 135 / 100);
            cb = Clamp255(cb * 135 / 100);
        }
        Put(DOOR_X[i], DOOR_Y[i], cr, cg, cb);
    }
    for (i = 0; i < WINDOW_N; i++)
    {
        Put(WINDOW_X[i], WINDOW_Y[i], g_light[42], g_light[43], g_light[44]);
    }
    if (g_light[45])
    {
        int spots_x[8] = {10, 13, 10, 13, 11, 12, 11, 12};
        int spots_y[8] = {22, 22, 23, 23, 21, 21, 24, 24};
        int spots_a[8] = {35, 35, 30, 30, 25, 25, 20, 20};
        for (i = 0; i < 8; i++)
        {
            int px = spots_x[i];
            int py = spots_y[i];
            int a = spots_a[i];
            Put(px, py,
                (g_r[py][px] * (100 - a) + 255 * a) / 100,
                (g_g[py][px] * (100 - a) + 150 * a) / 100,
                (g_b[py][px] * (100 - a) + 40 * a) / 100);
        }
    }

    DrawDigits(hour, minute, sun_elev);

    if (canvas != 0)
    {
        for (y = 0; y < PANEL; y++)
        {
            for (x = 0; x < PANEL; x++)
            {
                canvas->SetPixel(x, y, g_r[y][x], g_g[y][x], g_b[y][x]);
            }
        }
    }
}

static int Fail(const char* name, float got, float lo, float hi)
{
    if (got < lo || got > hi)
    {
        printf("FAIL %s got %.2f expected %.2f..%.2f\n", name, got, lo, hi);
        return 1;
    }
    printf("ok   %s %.2f\n", name, got);
    return 0;
}

int SkySelfCheck()
{
    int bad = 0;
    float se;
    float sa;
    float me;
    float ma;
    float mf;
    if (DaysFromCivil(1970, 1, 1) != 0)
    {
        printf("FAIL epoch day\n");
        bad = bad + 1;
    }
    if (DaysFromCivil(2000, 1, 1) != 10957L)
    {
        printf("FAIL j2000 day %ld\n", DaysFromCivil(2000, 1, 1));
        bad = bad + 1;
    }
    if (DaysFromCivil(2026, 11, 30) != 20787L)
    {
        printf("FAIL 2026-11-30 day %ld\n", DaysFromCivil(2026, 11, 30));
        bad = bad + 1;
    }
    if (Weekday(2026, 11, 30) != 1)
    {
        printf("FAIL weekday %d\n", Weekday(2026, 11, 30));
        bad = bad + 1;
    }
    if (FirstSunday(2026, 4) != 5 || FirstSunday(2026, 10) != 4)
    {
        printf("FAIL first sunday apr %d oct %d\n", FirstSunday(2026, 4), FirstSunday(2026, 10));
        bad = bad + 1;
    }
    if (OffsetForLocal(2026, 11, 30, 12, 0) != 11)
    {
        printf("FAIL nov offset\n");
        bad = bad + 1;
    }
    if (OffsetForLocal(2026, 7, 15, 12, 0) != 10)
    {
        printf("FAIL july offset\n");
        bad = bad + 1;
    }
    if (OffsetForLocal(2026, 4, 5, 2, 30) != 11 || OffsetForLocal(2026, 4, 5, 3, 30) != 10)
    {
        printf("FAIL april transition\n");
        bad = bad + 1;
    }
    if (OffsetForLocal(2026, 10, 4, 1, 30) != 10 || OffsetForLocal(2026, 10, 4, 3, 30) != 11)
    {
        printf("FAIL october transition\n");
        bad = bad + 1;
    }
    SunAndMoon(2026, 11, 30, 13, 8, 0, se, sa, me, ma, mf);
    bad = bad + Fail("noon elev", se, 72.5f, 75.2f);
    bad = bad + Fail("noon az", sa, 0.0f, 8.0f);
    SunAndMoon(2026, 11, 30, 5, 52, 0, se, sa, me, ma, mf);
    bad = bad + Fail("rise elev", se, -2.0f, 0.6f);
    bad = bad + Fail("rise az", sa, 110.0f, 126.0f);
    SunAndMoon(2026, 11, 30, 20, 25, 0, se, sa, me, ma, mf);
    bad = bad + Fail("set elev", se, -2.0f, 0.6f);
    bad = bad + Fail("set az", sa, 232.0f, 252.0f);
    SunAndMoon(2026, 11, 30, 8, 28, 0, se, sa, me, ma, mf);
    bad = bad + Fail("morning elev", se, 26.0f, 31.0f);
    bad = bad + Fail("morning az", sa, 88.0f, 104.0f);
    SunAndMoon(2026, 11, 24, 23, 0, 0, se, sa, me, ma, mf);
    bad = bad + Fail("full moon frac", mf, 0.95f, 1.01f);
    bad = bad + Fail("full moon elev", me, 15.0f, 40.0f);
    SunAndMoon(2026, 11, 9, 23, 30, 0, se, sa, me, ma, mf);
    bad = bad + Fail("new moon frac", mf, -0.01f, 0.06f);
    if (bad == 0)
    {
        printf("sky checks passed\n");
    }
    else
    {
        printf("%d sky checks failed\n", bad);
    }
    return bad == 0 ? 0 : 1;
}
