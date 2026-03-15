#include <windows.h>
#include <GL/gl.h>
#include <iostream>
#include <fstream>
#include <vector>
#include <chrono>
#include <string>
#pragma comment(lib, "opengl32.lib")

typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;
typedef void (APIENTRY* PFNGLGENBUFFERSPROC)(GLsizei, GLuint*);
typedef void (APIENTRY* PFNGLBINDBUFFERPROC)(GLenum, GLuint);
typedef void (APIENTRY* PFNGLBUFFERDATAPROC)(GLenum, GLsizeiptr, const void*, GLenum);
typedef void* (APIENTRY* PFNGLMAPBUFFERPROC)(GLenum, GLenum);
typedef GLboolean(APIENTRY* PFNGLUNMAPBUFFERPROC)(GLenum);
typedef void (APIENTRY* PFNGLDELETEBUFFERSPROC)(GLsizei, const GLuint*);
PFNGLGENBUFFERSPROC    glGenBuffers = nullptr;
PFNGLBINDBUFFERPROC    glBindBuffer = nullptr;
PFNGLBUFFERDATAPROC    glBufferData = nullptr;
PFNGLMAPBUFFERPROC     glMapBuffer = nullptr;
PFNGLUNMAPBUFFERPROC   glUnmapBuffer = nullptr;
PFNGLDELETEBUFFERSPROC glDeleteBuffers = nullptr;

#define GL_ARRAY_BUFFER        0x8892
#define GL_STREAM_DRAW         0x88E0
#define GL_READ_ONLY           0x88B8

const std::string TEST_FILENAME = "test_data.bin";
const size_t      FILE_SIZE_MB = 100;
const size_t      FILE_SIZE_BYTES = FILE_SIZE_MB * 1024 * 1024;

HWND  g_hWnd = nullptr;
HDC   g_hDC = nullptr;
HGLRC g_hGLRC = nullptr;
class Timer {
    std::chrono::high_resolution_clock::time_point start;
public:
    void Reset() { start = std::chrono::high_resolution_clock::now(); }
    double GetElapsedMillis() {
        auto end = std::chrono::high_resolution_clock::now();
        return std::chrono::duration<double, std::milli>(end - start).count();
    }
};
bool InitOpenGL() {
    WNDCLASSA wc = {};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = "OGL_Dummy";
    RegisterClassA(&wc);
    g_hWnd = CreateWindowA("OGL_Dummy", "", WS_OVERLAPPEDWINDOW, 0, 0, 1, 1, nullptr, nullptr, GetModuleHandle(nullptr), nullptr);
    if (!g_hWnd) { std::cout << "[Error] Window failed.\n"; return false; }
    g_hDC = GetDC(g_hWnd);
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    int pf = ChoosePixelFormat(g_hDC, &pfd);
    if (!pf || !SetPixelFormat(g_hDC, pf, &pfd)) { std::cout << "[Error] SetPixelFormat.\n"; return false; }
    g_hGLRC = wglCreateContext(g_hDC);
    if (!g_hGLRC || !wglMakeCurrent(g_hDC, g_hGLRC)) { std::cout << "[Error] GL context.\n"; return false; }
    glGenBuffers = (PFNGLGENBUFFERSPROC)wglGetProcAddress("glGenBuffers");
    glBindBuffer = (PFNGLBINDBUFFERPROC)wglGetProcAddress("glBindBuffer");
    glBufferData = (PFNGLBUFFERDATAPROC)wglGetProcAddress("glBufferData");
    glMapBuffer = (PFNGLMAPBUFFERPROC)wglGetProcAddress("glMapBuffer");
    glUnmapBuffer = (PFNGLUNMAPBUFFERPROC)wglGetProcAddress("glUnmapBuffer");
    glDeleteBuffers = (PFNGLDELETEBUFFERSPROC)wglGetProcAddress("glDeleteBuffers");
    if (!glGenBuffers || !glBindBuffer || !glBufferData || !glMapBuffer || !glUnmapBuffer || !glDeleteBuffers) {
        std::cout << "[Error] VBO extensions not supported.\n";
        std::cout << "glGenBuffers:    " << (void*)glGenBuffers << "\n";
        std::cout << "glBindBuffer:    " << (void*)glBindBuffer << "\n";
        std::cout << "glBufferData:    " << (void*)glBufferData << "\n";
        std::cout << "glMapBuffer:     " << (void*)glMapBuffer << "\n";
        std::cout << "glUnmapBuffer:   " << (void*)glUnmapBuffer << "\n";
        std::cout << "glDeleteBuffers: " << (void*)glDeleteBuffers << "\n";
        return false;
    }
    std::cout << "[OpenGL] " << (const char*)glGetString(GL_VERSION) << "\n";
    std::cout << "[OpenGL] " << (const char*)glGetString(GL_RENDERER) << "\n\n";
    return true;
}
void ShutdownOpenGL() {
    wglMakeCurrent(nullptr, nullptr);
    if (g_hGLRC) wglDeleteContext(g_hGLRC);
    if (g_hDC)   ReleaseDC(g_hWnd, g_hDC);
    if (g_hWnd)  DestroyWindow(g_hWnd);
}
void CreateDummyFile() {
    std::cout << "--- Генерация тестового файла (" << FILE_SIZE_MB << " MB) ---\n";
    std::ofstream outFile(TEST_FILENAME, std::ios::binary);
    std::vector<char> buffer(1024 * 1024, 'A');
    for (size_t i = 0; i < FILE_SIZE_MB; ++i)
        outFile.write(buffer.data(), buffer.size());
    outFile.close();
    std::cout << "Файл создан.\n\n";
}
std::vector<char> DiskToRAM() {
    Timer t; t.Reset();
    std::ifstream inFile(TEST_FILENAME, std::ios::binary | std::ios::ate);
    if (!inFile) { std::cout << "[Ошибка] Файл не найден!\n"; return {}; }
    std::streamsize size = inFile.tellg();
    inFile.seekg(0, std::ios::beg);
    std::vector<char> buf(size);
    if (inFile.read(buf.data(), size)) {
        double ms = t.GetElapsedMillis();
        std::cout << "[DISK -> RAM]  " << ms << " мс  (" << (FILE_SIZE_MB / (ms / 1000.0)) << " MB/s)\n";
        return buf;
    }
    return {};
}
GLuint RAMToVRAM(const std::vector<char>& data) {
    if (data.empty()) return 0;
    Timer t; t.Reset();
    GLuint vbo = 0;
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)data.size(), data.data(), GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glFinish();
    double ms = t.GetElapsedMillis();
    std::cout << "[RAM -> VRAM]  " << ms << " мс  (" << (FILE_SIZE_MB / (ms / 1000.0)) << " MB/s)\n";
    return vbo;
}
std::vector<char> VRAMToRAM(GLuint vbo, size_t size) {
    if (!vbo) return {};
    Timer t; t.Reset();
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    void* ptr = glMapBuffer(GL_ARRAY_BUFFER, GL_READ_ONLY);
    std::vector<char> buf;
    if (ptr) {
        buf.resize(size);
        memcpy(buf.data(), ptr, size);
        glUnmapBuffer(GL_ARRAY_BUFFER);
    }
    else {
        std::cout << "[VRAM -> RAM]  Ошибка маппинга!\n";
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glFinish();
    if (!buf.empty()) {
        double ms = t.GetElapsedMillis();
        std::cout << "[VRAM -> RAM]  " << ms << " мс  (" << (FILE_SIZE_MB / (ms / 1000.0)) << " MB/s)\n";
    }
    return buf;
}
void RAMToDisk(const std::vector<char>& data) {
    Timer t; t.Reset();
    std::ofstream outFile("output_test.bin", std::ios::binary);
    outFile.write(data.data(), data.size());
    outFile.close();
    double ms = t.GetElapsedMillis();
    std::cout << "[RAM -> DISK]  " << ms << " мс  (" << (FILE_SIZE_MB / (ms / 1000.0)) << " MB/s)\n";
}
int main() {
    SetConsoleOutputCP(CP_UTF8);
    if (!InitOpenGL()) { system("pause"); return 1; }
    std::cout << "=== TRANSFER SPEED TEST (OpenGL) ===\n\n";
    CreateDummyFile();
    std::cout << "Press Enter to start...\n";
    std::cin.get();
    std::cout << ">>> DISK -> RAM -> VRAM\n";
    std::vector<char> ramData = DiskToRAM();
    GLuint vbo = 0;
    if (!ramData.empty()) vbo = RAMToVRAM(ramData);
    std::cout << "\n>>> VRAM -> RAM -> DISK\n";
    if (vbo) {
        std::vector<char> backData = VRAMToRAM(vbo, ramData.size());
        glDeleteBuffers(1, &vbo);
        if (!backData.empty()) RAMToDisk(backData);
    }
    ShutdownOpenGL();
    std::cout << "\nDone.\n";
    system("pause");
    return 0;
}