// change to grid based system that get modified each frame

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <windows.h>
#include <conio.h>
#include <libavutil/imgutils.h>
#include <libavutil/samplefmt.h>
#include <libavutil/timestamp.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>

#define cellheight 120
#define cellwidth 30
#define nanoseconds 1000000

AVFormatContext *fmt_ctx = NULL;
AVCodecContext *video_dec_ctx = NULL;
const AVCodec *dec = NULL;
AVStream *st = NULL;
AVFrame *frame = NULL;
AVPacket *pkt = NULL;
CONSOLE_SCREEN_BUFFER_INFO csbi;
enum AVPixelFormat pix_fmt;
enum AVMediaType type;
int video_stream_idx = -1;
int width, height, stream_idx;
LARGE_INTEGER freq, now, loop_start, pause_start, pause_end, pause_duration; // frequency for measuring frametime

void draw_ui(int theight);

int main(int argc, char **argv)
{
    
    system("cls");
    int res = 0;
    QueryPerformanceFrequency(&freq);
    if (argc < 2)
    {
        printf("give a video to play\n");
        return 1;
    }
    char *filename = argv[1];
    res = avformat_open_input(&fmt_ctx, filename, NULL, NULL);
    if (res < 0)
    {
        printf("error opening the file");
        return 2;
    }
    res = avformat_find_stream_info(fmt_ctx, NULL);
    if (res < 0)
    {
        printf("error finding stream info\n");
        return 3;
    }
    res = av_find_best_stream(fmt_ctx, type, -1, -1, NULL, 0);
    if (res < 0)
    {
        printf("couldn't find %s stream in input file\n", av_get_media_type_string(type));
        return 4;
    }
    video_stream_idx = res;
    st = fmt_ctx -> streams[stream_idx];
    dec = avcodec_find_decoder(st -> codecpar -> codec_id);
    video_dec_ctx = avcodec_alloc_context3(dec);
    res = avcodec_parameters_to_context(video_dec_ctx, st -> codecpar);
    if (res < 0)
    {
        printf("couldn't copy codec parameters to decoder context\n");
        return 5;
    }
    res = avcodec_open2(video_dec_ctx, dec, NULL);
    if (res < 0)
    {
        printf("failed to open codec\n");
        return 6;
    }
    width = video_dec_ctx -> width;
    height = video_dec_ctx -> height;
    pix_fmt = video_dec_ctx -> pix_fmt;
    frame = av_frame_alloc();
    pkt = av_packet_alloc();
    if (!pkt)
    {
        printf("couldn't allocate packet\n");
        return 7;
    }
    char map[14] = {'.', ',', ':', ';', '-', '=', '+', 'x', 'X', '8', '0', 'S', '#', '@'};
    GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi); // get terminal window info to make the video scale with the terminal size
    int terminal_width = csbi.srWindow.Right - csbi.srWindow.Left - 1;
    int terminal_height = csbi.srWindow.Bottom - csbi.srWindow.Top - 2;
    int twidth = terminal_width;
    uint8_t pausestate = 0;
    int theight = theight > terminal_height? 
                            terminal_height:(twidth * height / width / 2);
    draw_ui(theight); // draw ui needs theight that's why we add it here
    double fps = av_q2d(av_guess_frame_rate(fmt_ctx, st, NULL));
    double frametime = nanoseconds / fps;
    //double pause_duration;
    char framebuf[(theight * (twidth + 1)) + 1];
    // first +1 is for '\n'
    // second +1 is for '\0'
    long framecount = 0;
    QueryPerformanceCounter(&loop_start);
    while (res = av_read_frame(fmt_ctx, pkt) >= 0)
    {
        if (_kbhit())
            {
                int c = _getch();
                if (c == 'p')
                {
                    pausestate = 1;
                }
            }
        if (pkt -> stream_index == video_stream_idx)
        {
            avcodec_send_packet(video_dec_ctx, pkt);
            // ascii rendering inside this if statement
            if (avcodec_receive_frame(video_dec_ctx, frame) >= 0)
            {
                if (pausestate) QueryPerformanceCounter(&pause_start);
                while (pausestate)
                {
                    if (_kbhit())
                    {
                        int c = _getch();
                        if (c == 'p')
                        {
                            QueryPerformanceCounter(&pause_end);
                            pause_duration.QuadPart = pause_end.QuadPart - pause_start.QuadPart;
                            loop_start.QuadPart += pause_duration.QuadPart; // for frame timing
                            pausestate = 0;
                        }
                    }
                }
                framecount++;
                int linesize = frame -> linesize[0]; 
                for (int i = 0; i < theight; i++)
                {
                    int x0 = i * height / theight;
                    int x1 = (i + 1) * height / theight;
                    for (int j = 0; j < twidth; j++)
                    {
                        int y0 = j  * width / twidth;
                        int y1 = (j + 1) * width / twidth;
                        long sum = 0;
                        int count = 0;
                        for (int x = x0; x < x1; x++)
                        {
                            for (int y = y0; y < y1; y++)
                            {
                                if (x >= height || y >= width)
                                {
                                    printf("frame bounds disrespected\n");
                                    printf("x = %d, y = %d\n", x, y);
                                    exit(1);
                                }
                                sum += frame -> data[0][x * linesize + y];
                                count++;
                            }
                        }
                        sum = sum / count;
                        framebuf[i * (twidth + 1) + j] = map[(sum * 13 + 127) / 255];
                    }
                    framebuf[i * (twidth + 1) + twidth] = '\n';
                }
                framebuf[theight * (twidth + 1)] = '\0';
                fputs(framebuf, stdout);
                double target = framecount * frametime;
                QueryPerformanceCounter(&now);
                double elapsed = (((double)now.QuadPart - (double)loop_start.QuadPart) * 1000000.0 / freq.QuadPart);
                double remaining = target - elapsed;
                if (remaining > 2)
                {
                    usleep(remaining - 1);
                }
                while (elapsed < target)
                {
                    QueryPerformanceCounter(&now);
                    elapsed = (((double)now.QuadPart - (double) loop_start.QuadPart) * 1000000.0 / freq.QuadPart);
                }
                printf("\033[H"); // "\033[H" means position the cursor at terminal location 1,1
                                  // replaces system("cls") tp fix flickering
            }
        }
    }

    getchar();
    system("cls");
    av_packet_free(&pkt);
    av_frame_free(&frame);
    avcodec_free_context(&video_dec_ctx);
    avformat_close_input(&fmt_ctx);
}

void draw_ui(int theight)
{
    for (int i = 0; i < theight; i++)
    {
        printf("\n");
    }
    printf("p - play");
}