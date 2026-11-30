#include "led-matrix.h"
#include "graphics.h"
#include "scene.h"

#include <unistd.h>
#include <stdio.h>
#include <cstdlib>
#include <iostream>
#include <cstring>
#include <ctime>
#include <signal.h>
#include <syslog.h>
#include <sys/time.h>
#include <string>

using namespace std;

using rgb_matrix::GPIO;
using rgb_matrix::RGBMatrix;
using rgb_matrix::FrameCanvas;

volatile bool interrupt_received = false;

static void InterruptHandler(int)
{
    syslog(LOG_NOTICE, "interrupt handler ");
    interrupt_received = true;
}

static int ParseInt(string s, int fallback)
{
    int n = (int)s.length();
    int i;
    int v = 0;
    if (n <= 0)
    {
        return fallback;
    }
    for (i = 0; i < n; i++)
    {
        int ch = s[i];
        if (ch < '0' || ch > '9')
        {
            return fallback;
        }
        v = v * 10 + (ch - '0');
    }
    return v;
}

static int StartsWith(string s, string prefix)
{
    int n = (int)prefix.length();
    int i;
    if ((int)s.length() < n)
    {
        return 0;
    }
    for (i = 0; i < n; i++)
    {
        if (s[i] != prefix[i])
        {
            return 0;
        }
    }
    return 1;
}

static int Leap(int y)
{
    if ((y % 400) == 0)
    {
        return 1;
    }
    if ((y % 100) == 0)
    {
        return 0;
    }
    if ((y % 4) == 0)
    {
        return 1;
    }
    return 0;
}

static void StepDay(int& y, int& m, int& d)
{
    int dim[12];
    dim[0] = 31;
    dim[1] = 28;
    dim[2] = 31;
    dim[3] = 30;
    dim[4] = 31;
    dim[5] = 30;
    dim[6] = 31;
    dim[7] = 31;
    dim[8] = 30;
    dim[9] = 31;
    dim[10] = 30;
    dim[11] = 31;
    if (Leap(y))
    {
        dim[1] = 29;
    }
    d = d + 1;
    if (d > dim[m - 1])
    {
        d = 1;
        m = m + 1;
        if (m > 12)
        {
            m = 1;
            y = y + 1;
        }
    }
}

static int g_demo = 0;
static int g_demo_speed = 60;
static int g_demo_init = 0;
static int g_base_y = 2026;
static int g_base_m = 1;
static int g_base_d = 1;
static double g_sim = 0.0;
static double g_prev = 0.0;

static void AdvanceDemo(int& y, int& mo, int& d, int& hh, int& mm, int& ss, int& millis)
{
    struct timeval tv;
    double now;
    double dt;
    int whole;
    gettimeofday(&tv, NULL);
    now = (double)tv.tv_sec + (double)tv.tv_usec / 1000000.0;
    if (!g_demo_init)
    {
        g_base_y = y;
        g_base_m = mo;
        g_base_d = d;
        g_sim = 0.0;
        g_prev = now;
        g_demo_init = 1;
    }
    dt = now - g_prev;
    g_prev = now;
    if (dt < 0.0)
    {
        dt = 0.0;
    }
    if (dt > 0.5)
    {
        dt = 0.5;
    }
    g_sim = g_sim + dt * (double)g_demo_speed * 60.0;
    while (g_sim >= 86400.0)
    {
        g_sim = g_sim - 86400.0;
        StepDay(g_base_y, g_base_m, g_base_d);
    }
    whole = (int)g_sim;
    hh = whole / 3600;
    mm = (whole / 60) % 60;
    ss = whole % 60;
    millis = (int)((g_sim - (double)whole) * 1000.0);
    y = g_base_y;
    mo = g_base_m;
    d = g_base_d;
}

static void Usage()
{
    cout << "sunlightclock [--led-brightness N] [--demo] [--demo-speed N] [seconds]" << endl;
    cout << "  --led-brightness N   panel brightness 1..100 (default 50)" << endl;
    cout << "  --demo                run a full Melbourne day on a loop" << endl;
    cout << "  --demo-speed N        simulated minutes per real second (default 60)" << endl;
    cout << "  seconds               exit after this many real seconds" << endl;
}

int main(int argc, char* argv[])
{
    int brightness = 50;
    int maxtime = 0;
    int i;
    GPIO io;
    RGBMatrix::Options opts;
    RGBMatrix* matrix;
    FrameCanvas* offscreen;
    time_t start_t;

    setlogmask(LOG_UPTO(LOG_NOTICE));
    openlog("sunlightclock", LOG_CONS | LOG_PID | LOG_NDELAY, LOG_LOCAL1);

    for (i = 1; i < argc; i++)
    {
        string arg(argv[i]);
        if (arg == "--help" || arg == "-h")
        {
            Usage();
            return 0;
        }
        if (arg == "--demo")
        {
            g_demo = 1;
            continue;
        }
        if (arg == "--led-brightness" || arg == "-b" || arg == "--brightness")
        {
            i = i + 1;
            if (i < argc)
            {
                brightness = ParseInt(string(argv[i]), brightness);
            }
            continue;
        }
        if (StartsWith(arg, "--led-brightness="))
        {
            brightness = ParseInt(arg.substr(17, 8), brightness);
            continue;
        }
        if (arg == "--demo-speed")
        {
            i = i + 1;
            if (i < argc)
            {
                g_demo_speed = ParseInt(string(argv[i]), g_demo_speed);
            }
            g_demo = 1;
            continue;
        }
        if (StartsWith(arg, "--demo-speed="))
        {
            g_demo_speed = ParseInt(arg.substr(13, 8), g_demo_speed);
            g_demo = 1;
            continue;
        }
        maxtime = ParseInt(arg, 0);
    }

    if (brightness < 1)
    {
        brightness = 1;
    }
    if (brightness > 100)
    {
        brightness = 100;
    }
    if (g_demo_speed < 1)
    {
        g_demo_speed = 1;
    }
    if (g_demo_speed > 1440)
    {
        g_demo_speed = 1440;
    }

    // Same GPIO init as pacmanclock: slowdown 1 (the library default).
    // RuntimeOptions is not used there either; pwm_bits 11 and a 130ns LSB
    // come from RGBMatrix::Options().
    if (!io.Init(1))
    {
        return 1;
    }

    opts.hardware_mapping = "adafruit-hat";
    opts.rows = 32;
    opts.cols = 32;
    opts.chain_length = 1;
    opts.parallel = 1;
    opts.pwm_bits = 11;
    opts.pwm_lsb_nanoseconds = 130;
    opts.scan_mode = 0;
    opts.row_address_type = 0;
    opts.multiplexing = 0;
    opts.disable_hardware_pulsing = true;
    opts.show_refresh_rate = false;
    opts.brightness = brightness;

    matrix = new RGBMatrix(&io, opts);
    offscreen = matrix->CreateFrameCanvas();

    signal(SIGTERM, InterruptHandler);
    signal(SIGINT, InterruptHandler);

    start_t = time(0);
    syslog(LOG_NOTICE, "sunlightclock brightness %d demo %d", brightness, g_demo);

    {
        double prev = -1.0;
        while (!interrupt_received)
        {
            long utc = (long)time(0);
            int y;
            int mo;
            int d;
            int hh;
            int mm;
            int ss;
            int millis;
            struct timeval tv;
            double now;
            float dt = 0.03f;
            MelbourneFromUnix(utc, y, mo, d, hh, mm, ss);
            gettimeofday(&tv, NULL);
            millis = (int)(tv.tv_usec / 1000);
            now = (double)tv.tv_sec + (double)tv.tv_usec / 1000000.0;
            if (prev >= 0.0)
            {
                dt = (float)(now - prev);
                if (dt < 0.0f)
                {
                    dt = 0.0f;
                }
                if (dt > 0.1f)
                {
                    dt = 0.1f;
                }
            }
            prev = now;
            if (g_demo)
            {
                AdvanceDemo(y, mo, d, hh, mm, ss, millis);
            }
            // Draw only into the back buffer. Clear here, never on the matrix
            // that the refresh thread is scanning. SwapOnVSync then flips it.
            offscreen->Clear();
            DrawSky(offscreen, y, mo, d, hh, mm, ss, millis, dt);
            offscreen = matrix->SwapOnVSync(offscreen);
            // Hold the frame so the panel can finish a PWM refresh. Redrawing
            // every vsync rewrites every pixel and starves that thread.
            usleep(25000);
            if (maxtime > 0 && difftime(time(0), start_t) > maxtime)
            {
                break;
            }
        }
    }

    matrix->Clear();
    delete matrix;
    syslog(LOG_NOTICE, "end of sunlightclock");
    return 0;
}
