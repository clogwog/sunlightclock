// Offline frames for sunlightclock. Not part of the Pi binary.
#include "scene.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

static unsigned long Crc32(const unsigned char* data, int n)
{
    unsigned long crc = 0xffffffffUL;
    int i;
    for (i = 0; i < n; i++)
    {
        int k;
        crc = crc ^ data[i];
        for (k = 0; k < 8; k++)
        {
            unsigned long bit = crc & 1UL;
            crc = crc >> 1;
            if (bit)
            {
                crc = crc ^ 0xedb88320UL;
            }
        }
    }
    return crc ^ 0xffffffffUL;
}

static unsigned long Adler32(const unsigned char* data, int n)
{
    unsigned long s1 = 1;
    unsigned long s2 = 0;
    int i;
    for (i = 0; i < n; i++)
    {
        s1 = (s1 + data[i]) % 65521UL;
        s2 = (s2 + s1) % 65521UL;
    }
    return (s2 << 16) | s1;
}

static void PutBe32(unsigned char* p, unsigned long v)
{
    p[0] = (unsigned char)((v >> 24) & 255);
    p[1] = (unsigned char)((v >> 16) & 255);
    p[2] = (unsigned char)((v >> 8) & 255);
    p[3] = (unsigned char)(v & 255);
}

static int WritePng(const char* path, const unsigned char* rgb, int width, int height)
{
    int stride = width * 3 + 1;
    int raw_n = stride * height;
    unsigned char* raw = new unsigned char[raw_n];
    int y;
    int x;
    unsigned char* z;
    int z_n;
    unsigned long adler;
    FILE* fp;
    unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    unsigned char ihdr[13];
    unsigned char chunk_head[8];
    unsigned long crc;
    unsigned char crc_b[4];
    int i;
    for (y = 0; y < height; y++)
    {
        raw[y * stride] = 0;
        for (x = 0; x < width; x++)
        {
            raw[y * stride + 1 + x * 3] = rgb[(y * width + x) * 3];
            raw[y * stride + 2 + x * 3] = rgb[(y * width + x) * 3 + 1];
            raw[y * stride + 3 + x * 3] = rgb[(y * width + x) * 3 + 2];
        }
    }
    z_n = raw_n + 6 * ((raw_n / 65535) + 1) + 6;
    z = new unsigned char[z_n];
    z[0] = 0x78;
    z[1] = 0x01;
    {
        int pos = 0;
        int zp = 2;
        while (pos < raw_n)
        {
            int chunk = raw_n - pos;
            int last;
            if (chunk > 65535)
            {
                chunk = 65535;
            }
            last = (pos + chunk >= raw_n) ? 1 : 0;
            z[zp++] = last ? 0x01 : 0x00;
            z[zp++] = (unsigned char)(chunk & 255);
            z[zp++] = (unsigned char)((chunk >> 8) & 255);
            z[zp++] = (unsigned char)((~chunk) & 255);
            z[zp++] = (unsigned char)(((~chunk) >> 8) & 255);
            for (i = 0; i < chunk; i++)
            {
                z[zp++] = raw[pos + i];
            }
            pos = pos + chunk;
        }
        adler = Adler32(raw, raw_n);
        z[zp++] = (unsigned char)((adler >> 24) & 255);
        z[zp++] = (unsigned char)((adler >> 16) & 255);
        z[zp++] = (unsigned char)((adler >> 8) & 255);
        z[zp++] = (unsigned char)(adler & 255);
        z_n = zp;
    }

    fp = fopen(path, "wb");
    if (!fp)
    {
        delete[] raw;
        delete[] z;
        return 1;
    }
    fwrite(sig, 1, 8, fp);
    PutBe32(ihdr, (unsigned long)width);
    PutBe32(ihdr + 4, (unsigned long)height);
    ihdr[8] = 8;
    ihdr[9] = 2;
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;
    PutBe32(chunk_head, 13);
    chunk_head[4] = 'I';
    chunk_head[5] = 'H';
    chunk_head[6] = 'D';
    chunk_head[7] = 'R';
    fwrite(chunk_head, 1, 8, fp);
    fwrite(ihdr, 1, 13, fp);
    crc = Crc32(chunk_head + 4, 4);
    {
        unsigned char both[17];
        for (i = 0; i < 4; i++)
        {
            both[i] = chunk_head[4 + i];
        }
        for (i = 0; i < 13; i++)
        {
            both[4 + i] = ihdr[i];
        }
        crc = Crc32(both, 17);
    }
    PutBe32(crc_b, crc);
    fwrite(crc_b, 1, 4, fp);

    PutBe32(chunk_head, (unsigned long)z_n);
    chunk_head[4] = 'I';
    chunk_head[5] = 'D';
    chunk_head[6] = 'A';
    chunk_head[7] = 'T';
    fwrite(chunk_head, 1, 8, fp);
    fwrite(z, 1, z_n, fp);
    {
        unsigned char* idat = new unsigned char[4 + z_n];
        idat[0] = 'I';
        idat[1] = 'D';
        idat[2] = 'A';
        idat[3] = 'T';
        for (i = 0; i < z_n; i++)
        {
            idat[4 + i] = z[i];
        }
        crc = Crc32(idat, 4 + z_n);
        delete[] idat;
    }
    PutBe32(crc_b, crc);
    fwrite(crc_b, 1, 4, fp);

    PutBe32(chunk_head, 0);
    chunk_head[4] = 'I';
    chunk_head[5] = 'E';
    chunk_head[6] = 'N';
    chunk_head[7] = 'D';
    fwrite(chunk_head, 1, 8, fp);
    crc = Crc32(chunk_head + 4, 4);
    PutBe32(crc_b, crc);
    fwrite(crc_b, 1, 4, fp);
    fclose(fp);
    delete[] raw;
    delete[] z;
    return 0;
}

static int ParseDate(const char* s, int& y, int& m, int& d)
{
    if (sscanf(s, "%d-%d-%d", &y, &m, &d) != 3)
    {
        return 1;
    }
    return 0;
}

static int ParseTime(const char* s, int& hh, int& mm)
{
    if (sscanf(s, "%d:%d", &hh, &mm) != 2)
    {
        return 1;
    }
    return 0;
}

static void Blit(Canvas& canvas, int scale, std::vector<unsigned char>& rgb, int& w, int& h)
{
    int y;
    int x;
    int sy;
    int sx;
    w = 32 * scale;
    h = 32 * scale;
    rgb.assign((size_t)w * (size_t)h * 3, 0);
    for (y = 0; y < 32; y++)
    {
        for (x = 0; x < 32; x++)
        {
            for (sy = 0; sy < scale; sy++)
            {
                for (sx = 0; sx < scale; sx++)
                {
                    int dx = x * scale + sx;
                    int dy = y * scale + sy;
                    int i = (dy * w + dx) * 3;
                    rgb[i] = (unsigned char)canvas.m_r[y][x];
                    rgb[i + 1] = (unsigned char)canvas.m_g[y][x];
                    rgb[i + 2] = (unsigned char)canvas.m_b[y][x];
                }
            }
        }
    }
}

static int RenderOne(int y, int m, int d, int hh, int mm, int ss, int millis, int scale, const char* path)
{
    Canvas canvas;
    std::vector<unsigned char> rgb;
    int w;
    int h;
    {
        int step;
        int steps = 14;
        for (step = 0; step < steps; step++)
        {
            DrawSky(&canvas, y, m, d, hh, mm, ss, millis, 0.12f);
        }
    }
    if (scale < 1)
    {
        scale = 1;
    }
    Blit(canvas, scale, rgb, w, h);
    if (WritePng(path, &rgb[0], w, h))
    {
        printf("could not write %s\n", path);
        return 1;
    }
    return 0;
}

int main(int argc, char** argv)
{
    int y = 2026;
    int m = 11;
    int d = 30;
    int hh = 12;
    int mm = 0;
    int millis = 0;
    int scale = 1;
    int frames = 72;
    int day_mode = 0;
    int check = 0;
    const char* out = "frame.png";
    const char* outdir = "frames";
    int i;
    for (i = 1; i < argc; i++)
    {
        if (strcmp(argv[i], "--check") == 0)
        {
            check = 1;
        }
        else if (strcmp(argv[i], "--day") == 0 && i + 1 < argc)
        {
            day_mode = 1;
            i = i + 1;
            ParseDate(argv[i], y, m, d);
        }
        else if (strcmp(argv[i], "--date") == 0 && i + 1 < argc)
        {
            i = i + 1;
            ParseDate(argv[i], y, m, d);
        }
        else if (strcmp(argv[i], "--time") == 0 && i + 1 < argc)
        {
            i = i + 1;
            ParseTime(argv[i], hh, mm);
        }
        else if (strcmp(argv[i], "--millis") == 0 && i + 1 < argc)
        {
            i = i + 1;
            millis = atoi(argv[i]);
        }
        else if (strcmp(argv[i], "--scale") == 0 && i + 1 < argc)
        {
            i = i + 1;
            scale = atoi(argv[i]);
        }
        else if (strcmp(argv[i], "--frames") == 0 && i + 1 < argc)
        {
            i = i + 1;
            frames = atoi(argv[i]);
        }
        else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc)
        {
            i = i + 1;
            out = argv[i];
        }
        else if (strcmp(argv[i], "--outdir") == 0 && i + 1 < argc)
        {
            i = i + 1;
            outdir = argv[i];
        }
        else
        {
            printf("usage: sunlightclock_preview --check\n");
            printf("       sunlightclock_preview --date YYYY-MM-DD --time HH:MM --out frame.png [--scale N]\n");
            printf("       sunlightclock_preview --day YYYY-MM-DD --frames 72 --outdir dir\n");
            return 1;
        }
    }
    if (check)
    {
        return SkySelfCheck();
    }
    if (day_mode)
    {
        char cmd[512];
        int f;
        if (frames < 1)
        {
            frames = 1;
        }
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", outdir);
        if (system(cmd) != 0)
        {
            printf("could not create %s\n", outdir);
            return 1;
        }
        for (f = 0; f < frames; f++)
        {
            int minute_of_day = (int)((long)f * 24L * 60L / frames);
            char path[512];
            hh = minute_of_day / 60;
            mm = minute_of_day % 60;
            millis = (f * 173) % 1000;
            snprintf(path, sizeof(path), "%s/frame_%02d.png", outdir, f);
            if (RenderOne(y, m, d, hh, mm, 0, millis, scale, path))
            {
                return 1;
            }
            printf("frame %02d %02d:%02d\n", f, hh, mm);
        }
        return 0;
    }
    return RenderOne(y, m, d, hh, mm, 0, millis, scale, out);
}
