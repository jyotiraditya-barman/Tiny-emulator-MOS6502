// main_gl.c
// Retro Apple-1 emulator frontend with OpenGL post-process CRT shader
// Build: gcc main_gl.c -o apple1_gl -lSDL2 -lGLEW -lGL -lpthread -lm

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <pthread.h>
#include <errno.h>
#include <unistd.h>

#include <SDL2/SDL.h>
#include <GL/glew.h>

/* Include your emulator internals: cpu.c and loadfile.c must provide:
   void cpu_init(uint8_t (*readfn)(uint16_t), void (*writefn)(uint16_t,uint8_t));
   void cpu_reset(void);
   void cpu_run(int);
   int loadFile(const char* path, uint8_t* dest);
   void cpu_print_state(void);
   If cpu.c/loadfile.c implement different names adjust accordingly.
*/
#include "cpu.c"
#include "loadfile.c"

// -------------- Config ----------------
static int CHARS_COLS = 40;
static int CHARS_ROWS = 24;
static int GLYPH_BASE_W = 8;
static int GLYPH_BASE_H = 8;
static int SCALE = 3;

// Visual params (user can tweak)
static float UNIFORM_BRIGHTNESS = 5.9f;    // <--- make screen bright (default high)
static float RETRO_BRIGHTNESS = 1.1f;
static float SCANLINE_OPACITY_X = 1.0f;
static float SCANLINE_OPACITY_Y = 1.0f;
static float VIGNETTE_OPACITY = 1.0f;
//static float VIGNETTE_STRENGTH = 0.6f;
static float CHROMA_SHIFT_PIX = 1.8f; // in pixels
static float VIGNETTE_STRENGTH = 0.9f;

static int RETRO_COLOR_SCHEME = 2;
static SDL_Color retro_colors[] = {
    {0,255,0,255}, {255,176,0,255}, {255,255,255,255}, {0,176,255,255}
};
// ---------------------------------------

static int WIN_W = 0, WIN_H = 0;
static int CHAR_W = 0, CHAR_H = 0;

// emulator memory & PIA registers (shared with cpu.c)
uint8_t memory[0x10000];
uint8_t crA = 0xa7, ddrA = 0, prA = 0;
uint8_t crB = 0xa7, ddrB = 0, prB = 0;

// font rom
unsigned char *font_rom = NULL;
size_t font_rom_size = 0;

// screen pixel buffer (RGBA)
uint8_t *pixel_buffer = NULL; // size WIN_W * WIN_H * 4

// char screen buffer
char *screenbuf = NULL;
int scr_x = 0, scr_y = 0;

// IO + threading
pthread_mutex_t io_mutex = PTHREAD_MUTEX_INITIALIZER;
volatile int key_available = 0;
unsigned char key_char = 0;
volatile int cpu_running = 0;
pthread_t cpu_thread;
unsigned char current_char_set = 3;
volatile bool use_sdl_textinput = true;

// ---------- helpers ----------
static inline uint8_t clamp_u8(int v){ if(v<0) return 0; if(v>255) return 255; return (uint8_t)v; }
static inline float clamp_f(float v,float a,float b){ if(v<a) return a; if(v>b) return b; return v; }

// ---------- font loading ----------
int load_font_rom(const char* fname){
    FILE *f = fopen(fname,"rb");
    if(!f){ fprintf(stderr,"Could not open font file %s\n", fname); return 0; }
    fseek(f,0,SEEK_END);
    font_rom_size = ftell(f);
    fseek(f,0,SEEK_SET);
    //font_rom = malloc(font_rom_size ? font_rom_size : 1);
    // line ~89
// font_rom = malloc(font_rom_size ? font_rom_size : 1);
font_rom = (unsigned char*)malloc(font_rom_size ? font_rom_size : 1);


    if(!font_rom){ fclose(f); fprintf(stderr,"Out of memory for font\n"); return 0; }
    size_t rd = fread(font_rom,1,font_rom_size,f);
    fclose(f);
    if(rd != font_rom_size) fprintf(stderr,"Warning: read %zu expected %zu\n", rd, font_rom_size);
    fprintf(stderr,"Loaded font ROM %zu bytes\n", font_rom_size);
    return 1;
}

const unsigned char* get_char_data(unsigned char c, unsigned char char_set){
    if(!font_rom || font_rom_size==0) return NULL;
    unsigned int bytes_per_set = 256u * 8u;
    unsigned int set_off = (unsigned int)char_set * bytes_per_set;
    unsigned int char_off = (unsigned int)c * 8u;
    unsigned int rom_off = set_off + char_off;
    if((size_t)rom_off + 8u > font_rom_size){
        rom_off = (unsigned int)c * 8u;
        if((size_t)rom_off + 8u > font_rom_size) return NULL;
    }
    return &font_rom[rom_off];
}

// ---------- draw glyphs into pixel_buffer ----------
void clear_pixel_buffer(){
    size_t total = (size_t)WIN_W * (size_t)WIN_H * 4;
    memset(pixel_buffer, 8, total); // dark background (approx)
}

// Draw one pixel (x,y) into pixel_buffer with RGBA (0..255)
static inline void put_pixel(int x,int y,uint8_t r,uint8_t g,uint8_t b,uint8_t a){
    if(x<0 || x>=WIN_W || y<0 || y>=WIN_H) return;
    size_t idx = ((size_t)y * WIN_W + x) * 4;
    pixel_buffer[idx+0] = r;
    pixel_buffer[idx+1] = g;
    pixel_buffer[idx+2] = b;
    pixel_buffer[idx+3] = a;
}

// Draw char at grid cx,cy scaled to CHAR_W x CHAR_H
void draw_char_to_buffer(char ch, int cx, int cy){
    const unsigned char* cd = get_char_data((unsigned char)ch, current_char_set);
    if(!cd) return;
    SDL_Color col = retro_colors[RETRO_COLOR_SCHEME];
    int base_x = cx * CHAR_W;
    int base_y = cy * CHAR_H;
    int px = CHAR_W / 8; if(px<1) px=1;
    int py = CHAR_H / 8; if(py<1) py=1;
    for(int row=0; row<8; ++row){
        unsigned char row_data = cd[row];
        for(int coln=0; coln<8; ++coln){
            if(row_data & (1 << (7 - coln))){
                // bloom-ish: draw a small filled box (we'll rely on shader bloom/brightness anyway)
                for(int yy=0; yy<py; ++yy){
                    for(int xx=0; xx<px; ++xx){
                        int px_x = base_x + coln*px + xx;
                        int px_y = base_y + row*py + yy;
                        put_pixel(px_x, px_y, col.r, col.g, col.b, 0xFF);
                    }
                }
            }
        }
    }
}

// Render whole char grid into pixel_buffer
void render_chars_into_buffer(){
    clear_pixel_buffer();
    for(int r=0; r<CHARS_ROWS; ++r){
        for(int c=0; c<CHARS_COLS; ++c){
            char ch = screenbuf[r*CHARS_COLS + c];
            if(!ch) ch = ' ';
            draw_char_to_buffer(ch, c, r);
        }
    }
    // cursor underscore
    if(((SDL_GetTicks()/500) & 1) == 0){
        SDL_Color col = retro_colors[RETRO_COLOR_SCHEME];
        int cy = scr_y * CHAR_H + CHAR_H - (CHAR_H/6);
        for(int x = scr_x*CHAR_W; x < scr_x*CHAR_W + CHAR_W; ++x){
            for(int y=cy; y<cy + (CHAR_H/6); ++y) put_pixel(x,y,col.r,col.g,col.b,0xFF);
        }
    }
}

// ---------- Memory mapped IO ----------
int kbhit_smart(){ return key_available; }
int getch_smart(){ int ch=0; pthread_mutex_lock(&io_mutex); if(key_available){ ch = key_char; key_available = 0; key_char = 0; } pthread_mutex_unlock(&io_mutex); return ch; }
uint8_t busRead(uint16_t address) {
    address &= 0xFFFF; /* defensive */

    switch (address) {
        case 0xd010: /* PIA A data */
            if (crA & 0x04) {
                /* input mode: if a key is available read it; avoid holding io_mutex while blocking */
                if (kbhit_smart()) {
                    uint8_t v = (uint8_t)getch_smart();
                    pthread_mutex_lock(&io_mutex);
                    prA = (uint8_t)(v | 0x80); /* mark high-bit = data-ready (keeps previous behavior) */
                    pthread_mutex_unlock(&io_mutex);
                    return prA;
                } else {
                    /* no char available: ensure PR's ready bit cleared while protecting register */
                    pthread_mutex_lock(&io_mutex);
                    prA &= 0x7F;
                    uint8_t out = prA;
                    pthread_mutex_unlock(&io_mutex);
                    return out;
                }
            } else {
                /* output / DDR view */
                return ddrA;
            }

        case 0xd011: /* PIA A control - return crA with bit updated to reflect keyboard state */
            if (kbhit_smart()) {
                pthread_mutex_lock(&io_mutex);
                crA |= 0x80;
                uint8_t out = crA;
                pthread_mutex_unlock(&io_mutex);
                return out;
            } else {
                pthread_mutex_lock(&io_mutex);
                crA &= 0x7F;
                uint8_t out = crA;
                pthread_mutex_unlock(&io_mutex);
                return out;
            }

        case 0xd012: /* PIA B data (terminal/keyboard) */
            pthread_mutex_lock(&io_mutex);
            {
                uint8_t out = (crB & 0x04) ? prB : ddrB;
                pthread_mutex_unlock(&io_mutex);
                return out;
            }

        case 0xd013: /* PIA B control */
            pthread_mutex_lock(&io_mutex);
            {
                uint8_t out = crB;
                pthread_mutex_unlock(&io_mutex);
                return out;
            }

        default: /* memory read with defensive bounds check */
            if (address < 0x10000) return memory[address];
            return 0xFF; /* out-of-range: return an obvious value */
    }
}

void scroll_up_one_line_locked(){
    size_t row_bytes = (size_t)CHARS_COLS;
    memmove(screenbuf, screenbuf + row_bytes, (size_t)(CHARS_ROWS - 1) * row_bytes);
    memset(screenbuf + (size_t)(CHARS_ROWS - 1) * row_bytes, ' ', row_bytes);
    scr_y = CHARS_ROWS - 1;
}

void busWrite(uint16_t address, uint8_t data){
  if (address == 0xd010) {
        if (crA & 0x4) prA = data;
        else ddrA = data;
        return;
    }
    if (address == 0xd011) { crA = data; return; }
    if (address == 0xd012) {
        if (crB & 0x4) {
            prB = data & 0x7f;
            pthread_mutex_lock(&io_mutex);
            if (prB == '\r' || prB == '\n') {
                scr_x = 0;
                scr_y++;
                if (scr_y >= CHARS_ROWS) {
                    scroll_up_one_line_locked();
                }
            } else if (prB == '\b') {
                if (scr_x > 0) {
                    scr_x--;
                    screenbuf[scr_y * CHARS_COLS + scr_x] = ' ';
                }
            } else if ((prB >= 32 && prB <= 126) || prB == 0) {
                screenbuf[scr_y * CHARS_COLS + scr_x] = (char)prB;
                scr_x++;
                if (scr_x >= CHARS_COLS) {
                    scr_x = 0;
                    scr_y++;
                    if (scr_y >= CHARS_ROWS) scroll_up_one_line_locked();
                }
            }
            pthread_mutex_unlock(&io_mutex);
        } else {
            ddrB = data;
        }
        return;
    }
    if (address == 0xd013) { crB = data; return; }
    memory[address] = data;
    }
   

// ---------- CPU thread ----------
void* cpu_thread_fn(void* arg){
    (void)arg;
    cpu_running = 1;
    cpu_run(0);
    cpu_running = 0;
    return NULL;
}

// ---------- OpenGL shader sources ----------
static const char *vs_src =
"#version 120\n"
"attribute vec2 aPos;\n"
"attribute vec2 aUV;\n"
"varying vec2 vUV;\n"
"void main(){ vUV = aUV; gl_Position = vec4(aPos,0.0,1.0); }\n";

static const char *fs_src =
"#version 120\n"
"uniform sampler2D uTex;\n"
"uniform vec2 uResolution; // width, height\n"
"uniform float uBrightness; // overall multiplier\n" 
"uniform float uRetroBrightness;\n"
"uniform float uScanX;\n"
"uniform float uScanY;\n"
"uniform float uVignetteStrength;\n"
"uniform float uVignetteOpacity;\n"
"uniform float uChromaShift; // pixels\n"
"varying vec2 vUV;\n"
"const float PI = 3.14159265358979323846;\n"
"float scanLineIntensity(float uv, float resolution, float opacity){\n"
"  float intensity = sin(uv * resolution * PI * 2.0);\n"
"  intensity = ((0.5 * intensity) + 0.5) * 0.9 + 0.1;\n" 
"  return pow(intensity, opacity);\n"
"}\n"
"float vignetteFactor(vec2 uv){\n"
"  vec2 c = vec2(0.5,0.5);\n" 
"  float d = distance(uv,c);\n" 
"  float maxd = length(vec2(0.5,0.5));\n" 
"  float nd = d / maxd;\n" 
"  float vig = pow(1.0 - nd, uVignetteOpacity);\n"
"  return clamp(vig, 0.0, 1.0);\n"
"}\n"
"void main(){\n"
"  vec2 uv = vUV;\n" 
"  vec2 res = uResolution;\n"
"  // chromatic aberration: sample red from left, blue from right\n"
"  vec2 shift = vec2(uChromaShift / res.x, 0.0);\n"
"  vec4 cR = texture2D(uTex, uv - shift);\n"
"  vec4 cG = texture2D(uTex, uv);\n"
"  vec4 cB = texture2D(uTex, uv + shift);\n"
"  vec3 base = vec3(cR.r, cG.g, cB.b);\n"
"  // brightness\n"
"  base *= uBrightness * uRetroBrightness;\n"
"  // scanlines (horizontal and vertical)\n"
"  if(uScanX > 0.0){ float sX = scanLineIntensity(uv.x, res.y, uScanX); base *= sX; }\n"
"  if(uScanY > 0.0){ float sY = scanLineIntensity(uv.y, res.x, uScanY); base *= sY; }\n"
"  // vignette\n"
"  float vig = vignetteFactor(uv);\n" 
"  float vig_strength = 1.0 - uVignetteStrength * (1.0 - vig);\n" 
"  base *= vig_strength;\n"
"  gl_FragColor = vec4(base, 1.0);\n"
"}\n";

// ---------- GL helpers ----------
static GLuint compile_shader(GLenum type, const char *src){
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok=0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if(!ok){
        char buf[1024]; glGetShaderInfoLog(s,1023,NULL,buf); fprintf(stderr,"Shader compile error: %s\n",buf);
        glDeleteShader(s); return 0;
    }
    return s;
}

static GLuint create_program(const char* vs,const char* fs){
    GLuint vs_s = compile_shader(GL_VERTEX_SHADER, vs);
    if(!vs_s) return 0;
    GLuint fs_s = compile_shader(GL_FRAGMENT_SHADER, fs);
    if(!fs_s){ glDeleteShader(vs_s); return 0; }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs_s);
    glAttachShader(prog, fs_s);
    glBindAttribLocation(prog, 0, "aPos");
    glBindAttribLocation(prog, 1, "aUV");
    glLinkProgram(prog);
    GLint ok=0; glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if(!ok){
        char buf[1024]; glGetProgramInfoLog(prog,1023,NULL,buf); fprintf(stderr,"Program link error: %s\n",buf);
        glDeleteProgram(prog); glDeleteShader(vs_s); glDeleteShader(fs_s); return 0;
    }
    glDeleteShader(vs_s); glDeleteShader(fs_s);
    return prog;
}

// ---------- Main OpenGL loop ----------
int sdl_gl_run(const char* fontfile){
    
    if(!load_font_rom(fontfile)) return 0;
    CHAR_W = GLYPH_BASE_W * SCALE;
    CHAR_H = GLYPH_BASE_H * SCALE;
    WIN_W = CHARS_COLS * CHAR_W;
    WIN_H = CHARS_ROWS * CHAR_H;

    if(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0){
        fprintf(stderr,"SDL_Init failed: %s\n", SDL_GetError()); return 0;
    }

    // Request GL 2.1 context (widely available)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_Window* win = SDL_CreateWindow(" Apple-1 ", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       WIN_W, WIN_H, SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if(!win){ fprintf(stderr,"SDL_CreateWindow: %s\n",SDL_GetError()); SDL_Quit(); return 0; }

    SDL_GLContext glctx = SDL_GL_CreateContext(win);
    if(!glctx){ fprintf(stderr,"SDL_GL_CreateContext: %s\n", SDL_GetError()); SDL_DestroyWindow(win); SDL_Quit(); return 0; }

    // init GLEW
    GLenum glew_err = glewInit();
    if(glew_err != GLEW_OK){ fprintf(stderr,"GLEW init error: %s\n", glewGetErrorString(glew_err)); SDL_GL_DeleteContext(glctx); SDL_DestroyWindow(win); SDL_Quit(); return 0; }

    glViewport(0,0,WIN_W, WIN_H);
    glDisable(GL_DEPTH_TEST);

    // create GL texture that we update each frame
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); // linear for slight smoothing
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // allocate storage (empty)
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, WIN_W, WIN_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    // create shader program
    GLuint prog = create_program(vs_src, fs_src);
    if(!prog){ fprintf(stderr,"Failed to create GL program\n"); SDL_GL_DeleteContext(glctx); SDL_DestroyWindow(win); SDL_Quit(); return 0; }

    // quad VBO: positions (clip space) and UVs
    float verts[] = {
        // x, y,   u, v
        -1.0f,  1.0f,  0.0f, 0.0f,
        -1.0f, -1.0f,  0.0f, 1.0f,
         1.0f, -1.0f,  1.0f, 1.0f,

        -1.0f,  1.0f,  0.0f, 0.0f,
         1.0f, -1.0f,  1.0f, 1.0f,
         1.0f,  1.0f,  1.0f, 0.0f
    };
    GLuint vbo; glGenBuffers(1,&vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);

    GLint loc_uResolution = glGetUniformLocation(prog, "uResolution");
    GLint loc_uBrightness = glGetUniformLocation(prog, "uBrightness");
    GLint loc_uRetroBrightness = glGetUniformLocation(prog, "uRetroBrightness");
    GLint loc_uScanX = glGetUniformLocation(prog, "uScanX");
    GLint loc_uScanY = glGetUniformLocation(prog, "uScanY");
    GLint loc_uVigStr = glGetUniformLocation(prog, "uVignetteStrength");
    GLint loc_uVigOp = glGetUniformLocation(prog, "uVignetteOpacity");
    GLint loc_uChromaShift = glGetUniformLocation(prog, "uChromaShift");
    GLint loc_uTex = glGetUniformLocation(prog, "uTex");



// line ~396
// pixel_buffer = malloc((size_t)WIN_W * (size_t)WIN_H * 4);
pixel_buffer = (uint8_t*)malloc((size_t)WIN_W * (size_t)WIN_H * 4);

// line ~397
// screenbuf = malloc((size_t)CHARS_COLS * (size_t)CHARS_ROWS);
screenbuf = (char*)malloc((size_t)CHARS_COLS * (size_t)CHARS_ROWS);
    // allocate buffers
   // pixel_buffer = malloc((size_t)WIN_W * (size_t)WIN_H * 4);
    //screenbuf = malloc((size_t)CHARS_COLS * (size_t)CHARS_ROWS);
    if(!pixel_buffer || !screenbuf){ fprintf(stderr,"Out of memory\n"); free(pixel_buffer); free(screenbuf); SDL_GL_DeleteContext(glctx); SDL_DestroyWindow(win); SDL_Quit(); return 0; }
    memset(screenbuf,' ', (size_t)CHARS_COLS * (size_t)CHARS_ROWS);

    SDL_StartTextInput();

    // spawn CPU thread
    if(pthread_create(&cpu_thread, NULL, cpu_thread_fn, NULL) != 0){
        fprintf(stderr,"Error creating CPU thread: %s\n", strerror(errno));
        free(pixel_buffer); free(screenbuf); SDL_GL_DeleteContext(glctx); SDL_DestroyWindow(win); SDL_Quit(); return 0;
    }
int to_sc_init =0;
    // main loop
    int running = 1;
    SDL_Event e;
    
    while(running){
        while(SDL_PollEvent(&e)){
            if(e.type == SDL_QUIT){ running = 0; break; }
            if(e.type == SDL_WINDOWEVENT){
                if(e.window.event == SDL_WINDOWEVENT_RESIZED){
                    int w = e.window.data1, h = e.window.data2;
                    glViewport(0,0,w,h);
                    // NOTE: current implementation doesn't dynamic reflow characters on resize;
                    // we keep using original WIN_W/WIN_H and centered scaling. You can implement scaling later.
                }
            }
         
            else if(e.type == SDL_KEYDOWN){
                   if(to_sc_init==0){
                //sleep();
    current_char_set = 0;
    to_sc_init = 1;
            }
                SDL_Keycode k = e.key.keysym.sym;
                if(k == SDLK_ESCAPE){ exit(1); break; }
                 else if (k == SDLK_F9) current_char_set = (current_char_set + 1) % 6;

                if(k >= SDLK_F1 && k <= SDLK_F4) RETRO_COLOR_SCHEME = (int)(k - SDLK_F1);
                else if(k == SDLK_F5) ; // could toggle scanlines etc (not wired in this snippet)
                else if(k == SDLK_RETURN || k == SDLK_KP_ENTER){
                    pthread_mutex_lock(&io_mutex);
                    key_char = '\r'; key_available = 1;
                    pthread_mutex_unlock(&io_mutex);
                } else if(k == SDLK_BACKSPACE){
                    pthread_mutex_lock(&io_mutex);
                    key_char = '\b'; key_available = 1;
                    pthread_mutex_unlock(&io_mutex);
                }
            } else if(e.type == SDL_TEXTINPUT){
                const char* txt = e.text.text;
                if(txt && txt[0]){
                    pthread_mutex_lock(&io_mutex);
                    unsigned char b = (unsigned char)txt[0];
                    if(b == '\r' || b == '\n'){ key_char = '\r'; key_available = 1; }
                    else if(b >= 32 && b <= 126){ key_char = b; key_available = 1; }
                    pthread_mutex_unlock(&io_mutex);
                }
            }
        }

        // render chars to pixel_buffer
        pthread_mutex_lock(&io_mutex);
        render_chars_into_buffer();
        pthread_mutex_unlock(&io_mutex);

        // upload pixel_buffer to GL texture
        glBindTexture(GL_TEXTURE_2D, tex);
        // use glTexSubImage2D for faster updates
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0,0, WIN_W, WIN_H, GL_RGBA, GL_UNSIGNED_BYTE, pixel_buffer);

        // draw full-screen quad with shader
        glClearColor(0.02f,0.02f,0.02f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(prog);

        // uniforms
        glUniform2f(loc_uResolution, (float)WIN_W, (float)WIN_H);
        glUniform1f(loc_uBrightness, UNIFORM_BRIGHTNESS);
        glUniform1f(loc_uRetroBrightness, RETRO_BRIGHTNESS);
        glUniform1f(loc_uScanX, SCANLINE_OPACITY_X);
        glUniform1f(loc_uScanY, SCANLINE_OPACITY_Y);
        glUniform1f(loc_uVigStr, VIGNETTE_STRENGTH);
        glUniform1f(loc_uVigOp, VIGNETTE_OPACITY);
        glUniform1f(loc_uChromaShift, CHROMA_SHIFT_PIX);
        glUniform1i(loc_uTex, 0); // texture unit 0

        // bind texture
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);

        // bind vbo & attribs
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

        glDrawArrays(GL_TRIANGLES, 0, 6);

        glDisableVertexAttribArray(0);
        glDisableVertexAttribArray(1);
        glUseProgram(0);

        SDL_GL_SwapWindow(win);
/*  system("clear");
      printf("PC=%04X A=%02X X=%02X Y=%02X SP=%02X P=%02X Cyc=%lu\n",
         cpu.PC, cpu.A, cpu.X, cpu.Y, cpu.SP, cpu.P, cpu.cycles);
 */      if(!cpu_running) running = 0;
        SDL_Delay(16);
    }

    // cleanup
    SDL_StopTextInput();
    if(cpu_running){ pthread_cancel(cpu_thread); pthread_join(cpu_thread, NULL); } else pthread_join(cpu_thread, NULL);

    glDeleteBuffers(1,&vbo);
    glDeleteProgram(prog);
    glDeleteTextures(1,&tex);
    free(pixel_buffer);
    free(screenbuf);
    SDL_GL_DeleteContext(glctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    free(font_rom);
    return 1;
}

int main(int argc,char** argv){
    
    if(argc < 4){
        fprintf(stderr,"Usage: %s <font8x8.bin> <basic.bin> <wozmon.bin> [scale]\n", argv[0]);
        return 1;
    }
    const char* fontfile = argv[1];
    const char* basic = argv[2];
    const char* wozmon = argv[3];
    if(argc >= 5){ int s=atoi(argv[4]); if(s>0 && s<=8) SCALE = s; }

    // load ROMs
    if(loadFile(basic, memory + 0xE000)) fprintf(stderr,"Warning loading BASIC\n"); else fprintf(stderr,"Loaded BASIC\n");
    if(loadFile(wozmon, memory + 0xFF00)) fprintf(stderr,"Warning loading WOZMON\n"); else fprintf(stderr,"Loaded WozMon\n");

    cpu_init(busRead, busWrite);
    cpu_reset();

    fprintf(stderr,"Starting emulator (scale=%d)\n", SCALE);

    if(!sdl_gl_run(fontfile)){
        fprintf(stderr,"Failed to run SDL+GL\n");
        return 1;
    }

    fprintf(stderr,"Emulation stopped.\n");
    cpu_print_state();
    return 0;
}
