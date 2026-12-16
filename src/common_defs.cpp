//--------------------------------------------------------------------------------
// Copyright 2019-2022 (c) Quanta Sciences, Rama Hoetzlein, ramakarl.com
//
// 
// * Derivative works may append the above copyright notice but should not remove or modify earlier notices.
//
// MIT License:
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and 
// associated documentation files (the "Software"), to deal in the Software without restriction, including without 
// limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, 
// and to permit persons to whom the Software is furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES 
// OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS 
// BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF 
// OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//

#include "common_defs.h"
#include <stdlib.h>
#include <stdio.h>
#include <stdarg.h>
#include <vector>
#include <string>
#include <algorithm>

#include <stdexcept>

#if defined(__ANDROID__)
    // Android
    #include <android/log.h>               // for Android printf logs
    // 64-bit stat
    #define _FILE_OFFSET_BITS 64    
    #include <sys/stat.h>
    struct stat        stinfo;
    #define osStat	   stat

#elif defined(_WIN32)
    // Windows
    #ifndef BUILD_CMDLINE
      #include <windows.h>
      #include <processthreadsapi.h>      // Process memory usage on Win32
      #include <psapi.h>  
    #endif
    // 64-bit stat
    #include <sys/stat.h>
    struct _stat64		 stinfo;
	  #define osStat	   _stat64

#else
    // Linux
    // 64-bit stat
    #define _FILE_OFFSET_BITS 64  
    #include <sys/stat.h>
    struct stat         stinfo;
    #define osStat	    stat
#endif


static std::vector<std::string> gPaths;

static xlong gMemStart = 0;       // amount of used memory when application starts

std::vector<std::string>& getGlobalPaths()
{
  return gPaths;
}

bool cuAvailable ()
{
  // indicate if CUDA was built with libmin
	#ifdef BUILD_CUDA
		return true;
	#else
		return false;
	#endif
}

void dbgprintf(const char * fmt, ...)
{
  // get formatted print  
  va_list  args;
  va_start (args, fmt);    
  
  // cross-platform print
  #if defined(_WIN32)
    vprintf( fmt, args);
  #elif defined(__ANDROID__)
    // android - use log_vprint 
    __android_log_vprint(ANDROID_LOG_DEBUG, "NAPP", fmt, args );
  #elif defined(__linux__)    
    vprintf( fmt, args);
    fflush(stdout);
  #endif
  
  va_end(args);
}

char getPathDelim()
{
    #ifdef _WIN32
        return '\\';
    #else
        return '/';
    #endif
}
char getPathDelimOpposite()
{
    #ifdef _WIN32
        return '/';
    #else
        return '\\';
    #endif
}

void addSearchPath ( const char* path )
{
  if (path==0x0) return;
  std::string pathstr = path;
  ::addSearchPath ( pathstr );
}


void addSearchPath(const std::string& path)
{ 
  if (path.empty()) return;

  // replace to match platform
  std::string p = path;
  std::replace(p.begin(), p.end(), getPathDelimOpposite(), getPathDelim());

  // every search path must be terminated with a delimiter. add one if needed 
  if (p.back() != getPathDelim()) {
    p += getPathDelim();
  }

  // check for path existence   
  std::string msg;
  if (getFileStat(p.c_str(), msg) > 0) {    
    gPaths.push_back(p);
  }   
}

int getFileStat ( const char* filename, std::string& msg)
{
  int result = osStat( filename, &stinfo );
  if (result != 0 ) {
    msg = strerror(errno);
    return 0;
  }
  msg = "";
  return stinfo.st_size;
}

bool getFileLocation ( const char* filename, char* outpath )
{
    bool result = getFileLocation ( filename, outpath, gPaths );
    return result;
}
bool getFileLocation ( const char* filename, char* outpath, std::vector<std::string> searchPaths )
{
    std::string msg;
    int result = 0;
    bool found = false;
    FILE* fp = fopen( filename, "rb" );
    if (fp) {
        found = true;
        strcpy ( outpath, filename );
    } else {        
        for (int i=0; i < searchPaths.size(); i++) {            
            if (searchPaths[i].empty() ) continue;
            sprintf ( outpath, "%s%s", searchPaths[i].c_str(), filename );            
            result = getFileStat ( (char*) outpath, msg );            
            if (result > 0) { found = true; break; }            
		        //fp = fopen( outpath, "rb" );
            //if (fp)	{ found = true;	break; }
        }
    }
    //if ( found ) fclose ( fp );
    return found;
}

bool getFileLocation ( const std::string filename, std::string& outpath )
{
    char instr[2048];
    char outstr[2048];
    strncpy_sc (instr, filename.c_str(), 2048 );
    bool result = getFileLocation ( instr, outstr, gPaths );
    outpath = outstr;
    return result;
}

xlong getFileSize ( const std::string filename )
{
    char instr[2048];
    strncpy_sc (instr, filename.c_str(), 2048) ;
    FILE* fp;
    fp = fopen ( instr, "rb");
    if ( fp==0x0 ) return 0;
    fseek64 ( fp, 0, SEEK_END );
    xlong fsize = ftell64 ( fp );
    fclose ( fp );

    return fsize;
}
xlong getFilePos ( FILE* fp )
{
    return ftell64 ( fp );
}

void getFileParts(std::string fname, std::string& path, std::string& name, std::string& ext)
{
    std::size_t slash = fname.find_last_of("/\\");
    if (slash == std::string::npos) {
        path = ""; slash = 0;
}
    else {
        path = fname.substr(0, slash);
        fname = fname.substr(slash + 1);		// strip off path
    }
    std::size_t pos1 = fname.find_first_of(".");
    if (pos1 != std::string::npos) {      
        name = fname.substr(0, pos1);
        ext = fname.substr(pos1 + 1);
    } else {
        name = fname;
        ext = "";       // no extension
    }  
    if (!path.empty() && path.back() != getPathDelim()) path += getPathDelim();
}

// getPathFixed - fixes paths or filenames /w paths
std::string getPathFixed (std::string str)
{
   if (str.empty()) return "";

  // replace slashes for current platform  
  size_t pos = 0;
  std::string from(1, getPathDelimOpposite());
  std::string to(1, getPathDelim());
  while ((pos = str.find(from, pos)) != std::string::npos) {		// switch to platform path
    str.replace(pos, from.length(), to);
    pos += to.length(); // Move past the replaced part
  }

  if (str.find(".") != std::string::npos) {
    // remove terminal / from files
    if (str.back() == getPathDelim()) str.pop_back();  
  } else {  
    // add terminal / to paths
    if (str.back() != getPathDelim()) str += getPathDelim();
  }
  
  return str;
}

void strParseArgs(int argc, char* argv[], argList_t& list)
{
  std::string args = "";
  
  // concatenate into string
  for (int n = 1; n < argc; n++) {
    args += std::string(argv[n]) + " ";
  }
  // parse 
  strParseArgs(args, list);  
}

void strParseArgs(std::string args, argList_t& list)
{  
  std::vector<std::string> arglist;
  std::string str = args;

  // split string on spaces
  size_t f1 = str.find_first_of(" ");
  while (f1 != std::string::npos) {
    arglist.push_back ( str.substr(0, f1) );
    str = str.substr(f1 + 1);
    f1 = str.find_first_of(" ");
  }
  arglist.push_back( str );

  // parse args
  std::string key, val;
  for (int n = 0; n < arglist.size(); n++) {
    if (!arglist[n].empty() && arglist[n][0] == '-') {
      key = arglist[n].substr(1);
      if (n + 1 < arglist.size() && !arglist[n+1].empty() && arglist[n + 1][0] != '-') {
        val = arglist[n + 1];        
      } else {
        val = "true";
      }
      list.emplace(key, val);
    }
  }
  if (arglist[0].size() > 0) {
    if (arglist[0][0] != '-') {
      list.emplace("default", arglist[0]);
    }
  }
}

std::string	getArg(std::string key, argList_t& list)
{
  // return value of the first key match
  auto it = list.find( key );
  if (it != list.end()) {    
    return it->second;    // returns first occurance    
  }  
  return "";  
}

bool getArgExists(std::string key, argList_t& list)
{
  // return true if the key exists
  auto it = list.find(key);
  if (it != list.end()) return true;
  return false;
}

bool getArgBool(std::string key, std::string match, argList_t& list)
{
  // return true if the key's value is found as 'match', otherwise false
  for (auto it = list.begin(); it != list.end(); it++) {
    if (it->first == key) {
      if (it->second == match) return true;
    }
  }
  return false;
}

void strncpy_sc ( char *dst, const char *src, size_t len)
{
#if defined(__ANDROID__)
    strlcpy (dst, src, len );
#elif defined(__linux__)
    strncpy ( dst, src, len );
#elif defined(_WIN32)
    strncpy ( dst, src, len );
#endif
}

void strncpy_sc (char *dst, size_t dstsz, const char *src, size_t len )
{
 #if defined(__ANDROID__)
    strlcpy (dst, src, len );
#elif defined(__linux__)
    strncpy( dst, src, len );
#elif defined(_WIN32)
    strncpy_s (dst, dstsz, src, len );
#endif
    
    /*//C11 standard
    //src or dest is a null pointer
    //dstsz or count is zero or greater than RSIZE_MAX
    //dstsz is less or equal strnlen_s(src, count), in other words, truncation would occur
    //overlap would occur between the source and the destination strings

    #define RSIZE_MAX INT64_MAX

        bool nullFailed = ( !src || !dst );
        bool sizeFailed = ( dstsz == 0 || dstsz > RSIZE_MAX || count == 0 || count > RSIZE_MAX );
        bool truncFailed = ( dstsz <= strnlen(src, count) );
        bool overlapFailed = false; // TODO - unsure of the test here

        if ( nullFailed || sizeFailed || truncFailed || overlapFailed ) {
            return;
            // TODO - return nice error
        } else {
            strlcpy ( dst, src, count );
        }
    #endif*/
}

void checkMem(xlong& total, xlong& used, xlong& app)
{
#ifdef WIN32
    struct _MEMORYSTATUSEX memx;
    memset(&memx, 0, sizeof(memx));
    memx.dwLength = sizeof(memx);

    GlobalMemoryStatusEx(&memx);
    total = memx.ullTotalPhys;
    used = memx.ullTotalPhys - memx.ullAvailPhys;

    PROCESS_MEMORY_COUNTERS pmc;

    BOOL result = GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
    app = 0;
    if (result)
        app = pmc.WorkingSetSize;
#endif
}


//------------------------------------------------------------- OPENGL
//
#ifdef BUILD_OPENGL
    
  
    const char * glErrorString(GLenum const err) 
    {
        switch (err) {        
        case GL_NO_ERROR:           return "Ok";  // opengl 2 errors (8)
        case GL_INVALID_ENUM:       return "GL_INVALID_ENUM";
        case GL_INVALID_VALUE:      return "GL_INVALID_VALUE";
        case GL_INVALID_OPERATION:  return "GL_INVALID_OPERATION";
        case GL_OUT_OF_MEMORY:      return "GL_OUT_OF_MEMORY";
        #ifndef __ANDROID__
          case GL_STACK_OVERFLOW:     return "GL_STACK_OVERFLOW";
          case GL_STACK_UNDERFLOW:    return "GL_STACK_UNDERFLOW";
          case GL_TABLE_TOO_LARGE:    return "GL_TABLE_TOO_LARGE";
        #endif
        case GL_INVALID_FRAMEBUFFER_OPERATION: return "GL_INVALID_FRAMEBUFFER_OPERATION";      // opengl 3 errors (1)        
        default:                    return "UNKNOWN"; 
        }
    }

    #if defined(__ANDROID__)
    
        bool checkGL(const char* msg, bool debug)
        {
          bool ok = true;
          GLenum err = glGetError();          
          if (err==GL_NO_ERROR && !debug) return true;
          dbgprintf ( "GL: %s %s\n", msg, (err==GL_NO_ERROR) ? "(OK)" : "(*** ERROR ***)");
          while (err != GL_NO_ERROR) {
            ok = false;
            const char* errString = glErrorString(err);
            dbgprintf( "  GL: err 0x%04X (%s)\n", err, errString ? errString : "unknown");
            err = glGetError();
          }
          return ok;
        }

        bool checkGLContext(const char* msg, bool debug)
        {
            return true;
        }

    #elif defined(__linux__)
        bool checkGL(const char* msg, bool debug) 
        {
	        bool ok = true;
          GLenum err = glGetError();          
          if (err==GL_NO_ERROR && !debug) return true;
          dbgprintf ( "GL: %s %s\n", msg, (err==GL_NO_ERROR) ? "(OK)" : "(*** ERROR ***)");
          while (err != GL_NO_ERROR) {
            ok = false;
            const char* errString = glErrorString(err);
            dbgprintf( "  GL: err 0x%04X (%s)\n", err, errString ? errString : "unknown");
            err = glGetError();
          }
          return ok;
	      }
        bool checkGLContext(const char* msg, bool debug)
        {
          return true;
        }

    #elif defined(_WIN32)

        bool checkGL(const char* msg, bool debug)
        {
          bool ok = true;
          GLenum err = glGetError();          
          if (err==GL_NO_ERROR && !debug) return true;
          dbgprintf ( "GL: %s %s\n", msg, (err==GL_NO_ERROR) ? "(OK)" : "(ERROR)");
          while (err != GL_NO_ERROR) {
            ok = false;
            const char* errString = glErrorString(err);
            dbgprintf( "  GL: err 0x%04X (%s)\n", err, errString ? errString : "unknown");
            err = glGetError();
          }
          return ok;
        }
        bool checkGLContext(const char* msg, bool debug)
        {
            if (debug) {
              HGLRC hctx = wglGetCurrentContext();
              HDC hdc = wglGetCurrentDC();
              HWND hwnd = WindowFromDC(hdc);

              GLint drawFBO = -1;
              GLint readFBO = -1;
              glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
              glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFBO);
              GLint drawBUF = -1;
              glGetIntegerv(GL_DRAW_BUFFER, &drawBUF);
              RECT rc;
              GetClientRect(hwnd, &rc);
              dbgprintf("GL: %s, WIN=%dx%d, HGLRC=%p HDC=%p, drawBUF=%d, drawFBO=%d, readFBO=%d\n", msg, rc.right - rc.left,
                          rc.bottom - rc.top, hctx, hdc, drawBUF, drawFBO, readFBO );
            }
            return true;
        };


    #endif
    
    //-------------------------------------------- Texture interface

    //-- texture compositing shader 
    static const char* g_tex_vertshader =
        "#version 300 es\n"
        "#extension GL_ARB_explicit_attrib_location : enable\n"
        "layout(location = 0) in vec3 vertex;\n"
        "layout(location = 1) in vec3 normal;\n"
        "layout(location = 2) in vec3 texcoord;\n"
        "uniform vec4 uCoords;\n"
        "uniform vec2 uScreen;\n"
        "out vec3 vtc;\n"
        "void main() {\n"
        "   vtc = texcoord * 0.5f + 0.5f;\n"
        "   gl_Position = vec4( -1.0f + (uCoords.x/uScreen.x) + (vertex.x+1.0f)*(uCoords.z-uCoords.x)/uScreen.x,\n"
        "                       -1.0f + (uCoords.y/uScreen.y) + (vertex.y+1.0f)*(uCoords.w-uCoords.y)/uScreen.y,\n"
        "                       0.0f, 1.0f );\n"
        "}\n";
    static const char* g_tex_fragshader =
        "#version 300 es\n"
        "  precision mediump float;\n"
        "  precision mediump int;\n"
        "uniform sampler2D uTex1;\n"
        "uniform sampler2D uTex2;\n"
        "uniform sampler2DArray uTex3;\n"
        "uniform int uLayer;\n"
        "uniform int uTexFlags;\n"
        "in vec3 vtc;\n"
        "layout(location = 0) out vec4 outColor;\n"
        "void main() {\n"
        "   vec4 op1, op2;\n"
        "   op1 = ((uTexFlags & 0x01)==0) ? texture ( uTex1, vtc.xy ) : texture ( uTex1, vec2(vtc.x, 1.0f-vtc.y) );\n"
        "   if ( (uTexFlags & 0x04) != 0 ) {\n"
        "        op2 = ((uTexFlags & 0x02)==0) ? texture ( uTex2, vtc.xy ) : texture ( uTex2, vec2(vtc.x, 1.0f-vtc.y) );\n"
        "        op1 = vec4( op1.xyz * (1.0f - op2.w) + op2.xyz * op2.w, 1.0f );\n"
        "   }\n"
        "   outColor = vec4( op1.xyz, 1.0f);\n"
        "}\n";

    //-- texture array 2D shader
    static const char* g_arr_vertshader =
      "#version 300 es\n"
      "#extension GL_ARB_explicit_attrib_location : enable\n"
      "layout(location = 0) in vec3 vertex;\n"
      "layout(location = 1) in vec3 normal;\n"
      "layout(location = 2) in vec3 texcoord;\n"
      "uniform vec4 uCoords;\n"
      "uniform vec2 uScreen;\n"
      "out vec3 vtc;\n"
      "void main() {\n"
      "   vtc = texcoord * 0.5f + 0.5f;\n"
      "   gl_Position = vec4( -1.0f + (uCoords.x/uScreen.x) + (vertex.x+1.0f)*(uCoords.z-uCoords.x)/uScreen.x,\n"
      "                       -1.0f + (uCoords.y/uScreen.y) + (vertex.y+1.0f)*(uCoords.w-uCoords.y)/uScreen.y,\n"
      "                       0.0f, 1.0f );\n"
      "}\n";
    static const char* g_arr_fragshader =
      "#version 300 es\n"
      "  precision mediump float;\n"
      "  precision mediump int;\n"
      "uniform sampler2D uTex1;\n"
      "uniform sampler2D uTex2;\n"
      "uniform sampler2DArray uTex3;\n"
      "uniform int uLayer;\n"
      "uniform int uTexFlags;\n"
      "in vec3 vtc;\n"
      "layout(location = 0) out vec4 outColor;\n"
      "void main() {\n"      
      "   outColor = texture ( uTex3, vec3(vtc.xy, uLayer) ) ;\n"
      "}\n";

    #define SHADRS   2
        
    TexInterface gTex;              // global texture interface

    struct nvVertex {
        nvVertex(float x1, float y1, float z1, float tx1, float ty1, float tz1) { x = x1; y = y1; z = z1; tx = tx1; ty = ty1; tz = tz1; }
        float	x, y, z;
        float	nx, ny, nz;
        float	tx, ty, tz;
    };
    struct nvFace {
        nvFace(unsigned int x1, unsigned int y1, unsigned int z1) { a = x1; b = y1; c = z1; }
        unsigned int  a, b, c;
    };

    void initBasicGL(bool debug)
    {
        // GLEW for Win and Linux only, should not be used on Android
        
        #ifndef __ANDROID__
          dbgprintf( "  initBasicGL: Initializing Glew for libmin.\n");
          glewInit();      // init glew pointers for libmin.dll
        #endif  

        int status;
        int maxLog = 65536, lenLog;
        char log[65536];

        // list of internal shaders
        const char** vertcode[SHADRS] = { &g_tex_vertshader, &g_arr_vertshader };
        const char** fragcode[SHADRS] = { &g_tex_fragshader, &g_arr_fragshader };

        // load each shader
        for (int n = 0; n < SHADRS; n++) {

            // Create a screen-space shader
            gTex.prog[n] = (int)glCreateProgram();
            GLuint vShader = (int)glCreateShader(GL_VERTEX_SHADER);
            glShaderSource(vShader, 1, (const GLchar**)vertcode[n], NULL);
            glCompileShader(vShader);
            glGetShaderiv(vShader, GL_COMPILE_STATUS, &status);
            if (!status) {
                glGetShaderInfoLog(vShader, maxLog, &lenLog, log);
                dbgprintf("*** Compile Error in init_screenquad vShader\n");
                dbgprintf("  %s\n", log);
            }
            GLuint fShader = (int)glCreateShader(GL_FRAGMENT_SHADER);
            glShaderSource(fShader, 1, (const GLchar**)fragcode[n], NULL);
            glCompileShader(fShader);
            glGetShaderiv(fShader, GL_COMPILE_STATUS, &status);
            if (!status) {
                glGetShaderInfoLog(fShader, maxLog, &lenLog, log);
                dbgprintf("*** Compile Error in init_screenquad fShader\n");
                dbgprintf("  %s\n", log);
            }
            glAttachShader(gTex.prog[n], vShader);            
            glAttachShader(gTex.prog[n], fShader);
            checkGL ("BasicGL: glAttachShader", debug );
            glLinkProgram(gTex.prog[n]);
            checkGL ("BasicGL: glLinkProgram", debug );
            glGetProgramiv(gTex.prog[n], GL_LINK_STATUS, &status);
            if (!status) {
                dbgprintf("*** Error! Failed to link in init_screenquad\n");
            }            

            // Get texture params
            gTex.utex1[n] = glGetUniformLocation(gTex.prog[n], "uTex1");
            gTex.utex2[n] = glGetUniformLocation(gTex.prog[n], "uTex2");
            gTex.utex3[n] = glGetUniformLocation(gTex.prog[n], "uTex3");
            gTex.ulayer[n] = glGetUniformLocation(gTex.prog[n], "uLayer");
            gTex.up0[n]   = glGetUniformLocation(gTex.prog[n], "uParam0");
            gTex.utexflags[n] = glGetUniformLocation(gTex.prog[n], "uTexFlags");
            gTex.ucoords[n] = glGetUniformLocation(gTex.prog[n], "uCoords");
            gTex.uscreen[n] = glGetUniformLocation(gTex.prog[n], "uScreen");
        }
        glBindVertexArray(0);

        // Create a screen-space quad VBO
        std::vector<nvVertex> verts;
        std::vector<nvFace> faces;
        verts.push_back(nvVertex(-1, -1, 0, -1, 1, 0));
        verts.push_back(nvVertex(1, -1, 0, 1, 1, 0));
        verts.push_back(nvVertex(1, 1, 0, 1, -1, 0));
        verts.push_back(nvVertex(-1, 1, 0, -1, -1, 0));
        faces.push_back(nvFace(0, 1, 2));
        faces.push_back(nvFace(2, 3, 0));

        glGenBuffers(1, (GLuint*)&gTex.vbo[0]);
        glGenBuffers(1, (GLuint*)&gTex.vbo[1]);
        checkGL("BasicGL: glGenBuffers (init_screenquad)", debug);
        glGenVertexArrays(1, (GLuint*)&gTex.vbo[2]);
        glBindVertexArray(gTex.vbo[2]);
        checkGL("BasicGL: glGenVertexArrays (init_screenquad)", debug);
        glBindBuffer(GL_ARRAY_BUFFER, gTex.vbo[0]);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(nvVertex), &verts[0].x, GL_STATIC_DRAW);
        checkGL("BasicGL: glBufferData[V] (init_screenquad)", debug);
        glVertexAttribPointer(0, 3, GL_FLOAT, false, sizeof(nvVertex), 0);			// pos
        glVertexAttribPointer(1, 3, GL_FLOAT, false, sizeof(nvVertex), (void*)12);	// norm
        glVertexAttribPointer(2, 3, GL_FLOAT, false, sizeof(nvVertex), (void*)24);	// texcoord
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gTex.vbo[1]);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, faces.size() * 3 * sizeof(int), &faces[0].a, GL_STATIC_DRAW);
        checkGL("BasicGL: glBufferData[F] (init_screenquad)", debug);
    }

    void createTexGL(int& glid, int w, int h, int clamp, int fmt, int typ, int filter)
    {
        if (glid != -1) glDeleteTextures(1, (GLuint*)&glid);
        glGenTextures(1, (GLuint*)&glid);
        glBindTexture(GL_TEXTURE_2D, glid);

        #ifndef __ANDROID__
            int texDims[2];
            checkGL("glBindTexture (createTexGL)");
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &texDims[0]);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &texDims[1]);
            if (texDims[0] == w && texDims[1] == h) return;     // performance
            checkGL("getTexLevelParam (createTexGL)");
        #endif

        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, clamp);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, clamp);
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, w, h, 0, GL_RGBA, typ, 0);
        checkGL("glTexImage2D (createTexGL)");

        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void clearGL()
    {
        glClearDepthf (1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void renderTexGL(int w, int h, int glid, char inv1)
    {
        renderTexGL((float)0, (float)0, (float)w, (float)h, glid, inv1);
    }
    void renderTexGL(float x1, float y1, float x2, float y2, int glid1, char inv1)
    {
        // Prepare pipeline   
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);        

        // Get viewport dimensions (actual pixels)
        float screen[4];
        glGetFloatv(GL_VIEWPORT, screen);       

        glBindVertexArray(gTex.vbo[2]);
        int s = 0;
        glUseProgram(gTex.prog[s]);    
        glActiveTexture(GL_TEXTURE0);        
        glBindTexture(GL_TEXTURE_2D, glid1);        
        glUniform1i(gTex.utex1[s], 0);
        glUniform4f(gTex.ucoords[s], x1, y1, x2, y2);                     // Select texture    
        glUniform2f(gTex.uscreen[s], (float)screen[2], (float)screen[3]);        
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);
        glBindBuffer(GL_ARRAY_BUFFER, gTex.vbo[0]);                     // Select VBO	
        glVertexAttribPointer(0, 3, GL_FLOAT, false, sizeof(nvVertex), 0);
        glVertexAttribPointer(1, 3, GL_FLOAT, false, sizeof(nvVertex), (void*)12);
        glVertexAttribPointer(2, 3, GL_FLOAT, false, sizeof(nvVertex), (void*)24);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gTex.vbo[1]);
        int flags = inv1;
        glUniform1i(gTex.utexflags[s], flags);    // inversion flag
        glDrawElementsInstanced(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0, 1);
        
        glUseProgram(0);
        glDepthMask(GL_TRUE);
    }

    void renderTexArrayGL(float x1, float y1, float x2, float y2, int texID, int layer)
    {
      // Prepare pipeline   
      glDisable(GL_DEPTH_TEST);
      glDisable(GL_CULL_FACE);
      glDepthMask(GL_FALSE);

      // Get viewport dimensions (actual pixels)
      float screen[4];
      glGetFloatv(GL_VIEWPORT, screen);

      glBindVertexArray(gTex.vbo[2]);
      int s = 1;    // <-- texture array shader
      glUseProgram(gTex.prog[s]);
      glActiveTexture(GL_TEXTURE0);
      glEnable(GL_TEXTURE_2D_ARRAY);
      glBindTexture(GL_TEXTURE_2D_ARRAY, texID);
      glUniform1i(gTex.utex3[s], 0);
      glUniform4f(gTex.ucoords[s], x1, y1, x2, y2);                     // Select texture    
      glUniform2f(gTex.uscreen[s], (float)screen[2], (float)screen[3]);
      glUniform1i(gTex.ulayer[s], layer );
      glEnableVertexAttribArray(0);
      glEnableVertexAttribArray(1);
      glEnableVertexAttribArray(2);
      glBindBuffer(GL_ARRAY_BUFFER, gTex.vbo[0]);                     // Select VBO	
      glVertexAttribPointer(0, 3, GL_FLOAT, false, sizeof(nvVertex), 0);
      glVertexAttribPointer(1, 3, GL_FLOAT, false, sizeof(nvVertex), (void*)12);
      glVertexAttribPointer(2, 3, GL_FLOAT, false, sizeof(nvVertex), (void*)24);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gTex.vbo[1]);
      int flags = 0;
      glUniform1i(gTex.utexflags[s], flags);    // inversion flag
      glDrawElementsInstanced(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0, 1);

      glUseProgram(0);
      glDepthMask(GL_TRUE);
    }

    void compositeTexGL(float blend, int w, int h, int glid1, int glid2, char inv1, char inv2)
    {
        // Prepare pipeline   
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);

        glBindVertexArray(gTex.vbo[2]);                                // Select shader
        //checkGL("compositeTexGL::glBindVertexArray");

        int s = 0;  // shader #
        glUseProgram(gTex.prog[s]);
        //checkGL("compositeTexGL::glUseProgram");
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glEnableVertexAttribArray(2);

        glUniform4f(gTex.ucoords[s], 0, 0, float(w), float(h));                     // Select texture    
        glUniform2f(gTex.uscreen[s], float(w), float(h));

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, glid1);                         // Bind two textures
        glUniform1i(gTex.utex1[s], 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, glid2);
        glUniform1i(gTex.utex2[s], 1);        
        //checkGL("compositeTexGL::glBindTexture");

        glBindBuffer(GL_ARRAY_BUFFER, gTex.vbo[0]);                     // Select VBO	
        glVertexAttribPointer(0, 3, GL_FLOAT, false, sizeof(nvVertex), 0);
        glVertexAttribPointer(1, 3, GL_FLOAT, false, sizeof(nvVertex), (void*)12);
        glVertexAttribPointer(2, 3, GL_FLOAT, false, sizeof(nvVertex), (void*)24);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gTex.vbo[1]);
        //checkGL("compositeTexGL::glBindBuffer");

        int flags = inv1 | (inv2 << 1) | 4;
        glUniform1i(gTex.utexflags[s], flags);    // inversion flag

        glDrawElementsInstanced(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0, 1);

        //checkGL("compositeTexGL::compositeTexGL");
        glUseProgram(0);
        glDepthMask(GL_TRUE);

    }


#else
    //-- not using opengl
    void checkGL(const char* msg)   { dbgprintf("WARNING: OpenGL not enabled.\n"); }
    void initTexGL()                { dbgprintf("WARNING: OpenGL not enabled.\n"); }
    void clearGL()                  { dbgprintf("WARNING: OpenGL not enabled.\n"); }
    void createTexGL(int& glid, int w, int h, int clamp = 0x812D, int fmt = 0x8058, int typ = 0x1401, int filter = 0x2601) { dbgprintf("WARNING: OpenGL not enabled.\n"); }
    void renderTexGL(int w, int h, int glid, char inv1 = 0) { dbgprintf("WARNING: OpenGL not enabled.\n"); }
    void renderTexGL(float x1, float y1, float x2, float y2, int glid1, char inv1 = 0) { dbgprintf("WARNING: OpenGL not enabled.\n"); }
    void compositeTexGL(float blend, int w, int h, int glid1, int glid2, char inv1 = 0, char inv2 = 0) { dbgprintf("WARNING: OpenGL not enabled.\n"); }
#endif

