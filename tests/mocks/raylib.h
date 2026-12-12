#ifndef TEST_RAYLIB_H
#define TEST_RAYLIB_H

#include <stdbool.h>

typedef struct { int id; } Sound;
typedef struct { int id; bool looping; } Music;
typedef struct {
    unsigned frameCount;
    unsigned sampleRate;
    unsigned sampleSize;
    unsigned channels;
    void *data;
} Wave;

typedef struct { unsigned char r, g, b, a; } Color;
typedef struct { float x, y; } Vector2;
typedef struct { float x, y, width, height; } Rectangle;
typedef struct { void *data; int width, height, mipmaps, format; } Image;
typedef struct { unsigned int id; int width, height, mipmaps, format; } Texture2D;
typedef struct { int value, offsetX, offsetY, advanceX; Image image; } GlyphInfo;
typedef struct {
    int baseSize;
    int glyphCount;
    int glyphPadding;
    Texture2D texture;
    Rectangle *recs;
    GlyphInfo *glyphs;
} Font;

enum { LOG_WARNING = 4 };
enum { TEXTURE_FILTER_BILINEAR = 1 };

void InitAudioDevice(void);
bool IsAudioDeviceReady(void);
void CloseAudioDevice(void);
void SetMasterVolume(float volume);
Sound LoadSound(const char *caminho);
bool IsSoundValid(Sound som);
void SetSoundVolume(Sound som, float volume);
void PlaySound(Sound som);
void StopSound(Sound som);
void UnloadSound(Sound som);
Wave LoadWave(const char *caminho);
bool IsWaveValid(Wave onda);
void WaveCrop(Wave *onda, int primeiro, int ultimo);
Sound LoadSoundFromWave(Wave onda);
void UnloadWave(Wave onda);
Music LoadMusicStream(const char *caminho);
bool IsMusicValid(Music musica);
void SetMusicVolume(Music musica, float volume);
void PlayMusicStream(Music musica);
void UpdateMusicStream(Music musica);
void UnloadMusicStream(Music musica);
void TraceLog(int nivel, const char *formato, ...);

unsigned char *LoadFileData(const char *caminho, int *tamanho);
void UnloadFileData(unsigned char *dados);
Font LoadFontFromMemory(const char *tipo, const unsigned char *dados, int tamanho, int pixels, int *pontos,
                        int total_de_pontos);
void UnloadFont(Font fonte);
void UnloadImage(Image imagem);
void SetTextureFilter(Texture2D textura, int filtro);
Font GetFontDefault(void);
int GetGlyphIndex(Font fonte, int ponto);
int GetCodepointNext(const char *texto, int *bytes);
void DrawTextCodepoint(Font fonte, int ponto, Vector2 posicao, float tamanho, Color cor);
void DrawText(const char *texto, int x, int y, int tamanho, Color cor);
int MeasureText(const char *texto, int tamanho);

#endif
