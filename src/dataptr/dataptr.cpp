//--------------------------------------------------------------------------------
// Copyright 2007-2022 (c) Quanta Sciences, Rama Hoetzlein, ramakarl.com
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
#include "dataptr.h"

#ifdef BUILD_OPENGL
  #ifdef _WIN32
    #define GLEW_NO_GLU
    #include <GL/glew.h>
  #endif
#endif
#ifdef BUILD_CUDA
	#include "common_cuda.h"
#endif

int DataPtr::mFBO = -1;
int DataPtr::gDataptrErr = 0;

int getTypeSize(uchar dtype)
{
  int sz = 0;
  switch (dtype) {
  case DT_UCHAR:    sz = sizeof(uchar); break;
  case DT_UCHAR3:   sz = 3 * sizeof(uchar); break;
  case DT_USHORT3:  sz = 3 * sizeof(ushort); break;
  case DT_UCHAR4:   sz = 4 * sizeof(uchar); break;
  case DT_USHORT:   sz = sizeof(ushort); break;
  case DT_INT:      sz = sizeof(int); break;
  case DT_UINT:     sz = sizeof(unsigned int); break;
  case DT_UINT64:   sz = sizeof(xlong); break;
  case DT_FLOAT:    sz = sizeof(float); break;
  case DT_FLOAT4:   sz = 4 * sizeof(float); break;
  default:
    dbgprintf ( "*** ERROR: getTypeSize unknown type %d\n", int(dtype) );
    assert(0);
  };  
  return sz;
}


DataPtr::~DataPtr()
{
	// must be explicitly freed
}

void DataPtr::Clear ()
{
  if ( mCpu != 0x0 ) free (mCpu);          // free cpu memory

  #ifdef BUILD_OPENGL
    if ( mUseFlags & DT_GLTEX ) {
		#ifdef BUILD_CUDA
			if ( mUseFlags & DT_CUINTEROP ) {				// release cuda-gl interop
				if ( mGrsc != 0x0 ) cuGraphicsUnregisterResource ( mGrsc );
				mGrsc=0; mGpu = 0;
			}
		#endif
      if (mGLID != -1 ) {
        glDeleteTextures ( 1, (GLuint*) &mGLID );    // free GL texture
        checkGL ("glDeleteTextures (DataPtr::Clear)", false);
      }
    }
    if ( mUseFlags & DT_GLVBO ) {
      if (mGLID != -1 ) {
        glDeleteBuffers ( 1, (GLuint*) &mGLID );    // free GL buffer
        checkGL ("glDeleteBuffers (DataPtr::Clear)", false);
      }
    }
    #ifdef BUILD_CUDA
      if ( mUseFlags & DT_CUMEM ) {      // release cuda-gl interop
        if ( mGrsc != 0x0 ) cuGraphicsUnregisterResource ( mGrsc );
        mGrsc=0; mGpu = 0;
      }
    #endif
  #endif
  #ifdef BUILD_CUDA
    if ( mUseFlags & DT_CUMEM ) {        // free cuda linear memory
      cuCheck ( cuMemFree (mGpu), "DataPtr:Clear", "cuMemFree", "", false );
      mGpu = 0;
    }
  #endif

  mCpu = 0;
  mGLID = -1;
  mNum = 0; mMax = 0; mSize = 0;
}


void DataPtr::SetUsage (uchar flags, uchar dt, int rx, int ry, int rz )
{
  mUseType = dt;
  mUseFlags = flags;

  // usage checks should go here  
  if ( rz != -1) { mUseRX=rx; mUseRY=ry; mUseRZ=rz; }
}

void DataPtr::SetUsage (uchar flags )
{
  mUseFlags = flags;
}

// **NOTE**: In future this should be renamed AppendNewUsage
//
void DataPtr::UpdateUsage ( uchar flags )
{
  mUseFlags |= flags;                       // append usage, e.g. GPU

  Append ( mStride, 0, mCpu, mUseFlags );   // reallocate on new usage

  mNum = mMax;
  Commit ();                                // commit to new usage
}

void DataPtr::ResizeCPU ( uint64_t newsz )
{
   if (mCpu != 0x0) free(mCpu);
   char* newdata = (char*) malloc(newsz);
   mCpu = newdata;
   mSize = newsz;
}

void DataPtr::ReallocateCPU ( uint64_t oldsz, uint64_t newsz )
{
  if ( oldsz == newsz ) return;
  char* newdata = (char*) malloc ( newsz );
  if ( mCpu != 0x0 ) {
    memcpy ( newdata, mCpu, oldsz );
    free ( mCpu );
  }
  mCpu = newdata;
}

void DataPtr::Resize ( int stride, uint64_t added_sz, char* dat, uchar dest_flags )
{
  Clear();
  Append ( stride, added_sz, dat, dest_flags );
}

int DataPtr::Append ( int stride, uint64_t added_sz, char* dat, uchar dest_flags )
{  
  bool mbDebug = false;

  mStride = stride;

  // Update size
  uint64_t old_size = mSize;
  uint64_t added_size = added_sz;  
  uint64_t new_size = old_size + added_size;
  #ifdef BUILD_CUDA
    DataPtr newdat;
    newdat.mCpu = 0x0;
    newdat.mGLID = -1;
    newdat.mGpu = 0;
  #endif  
  mSize = new_size;
  mMax = mSize / stride;
  mUseFlags = dest_flags;

  if ( new_size==0 ) return 0;

  // CPU allocation
  if ( (dest_flags & DT_CPU) && (added_size > 0) ) {
    ReallocateCPU ( old_size, new_size );
    if ( dat != 0x0 && mCpu != 0 ) {
      memcpy ( mCpu + old_size, dat, added_size );
    }
  }
  char* src = (dat!=0) ? dat : mCpu;

  // GPU allocation
  #ifdef BUILD_OPENGL
    // OpenGL Texture
    if ( dest_flags & DT_GLTEX ) {              

      // check for errors first
      if ( !checkGL( "Start of DataPtr::Append.", false) ) {
        dbgprintf( "Traceback from here.\n");
      }

      if ( mGLID==-1 ) { 
        glGenTextures( 1, (GLuint*) &mGLID );
        checkGL ( "glGenTextures (DataPtr::Append)", false );
        // dbgprintf ( "New GLID: %d\n", mGLID );
      } else {
        // dbgprintf ( "Reuse GLID: %d\n", mGLID );
      }
      glBindTexture ( GL_TEXTURE_2D, mGLID );
      

      glPixelStorei ( GL_PACK_ALIGNMENT, 1 );
      glPixelStorei ( GL_UNPACK_ALIGNMENT, 1 );     // must be 1 for DT_UCHAR3
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

      if (mUseRX==0 || mUseRY==0) dbgprintf("***ERROR*** DataPtr::Append. UseRX/RY is 0. Set usage.\n");

      checkGL ( "glBindTexture (DataPtr::Append)", false );
      switch (mUseType) {
      case DT_UCHAR:    glTexImage2D ( GL_TEXTURE_2D, 0, GL_R8,     mUseRX, mUseRY, 0, GL_RED,  GL_UNSIGNED_BYTE, src );  break;
      case DT_UCHAR3:   glTexImage2D ( GL_TEXTURE_2D, 0, GL_RGB8,   mUseRX, mUseRY, 0, GL_RGB,  GL_UNSIGNED_BYTE, src );  break; // <-- NOTE: GL_RGBA8 (4 chan) as GL_RGB8 (3 chan) not supported by CUDA interop
      case DT_USHORT3:  glTexImage2D ( GL_TEXTURE_2D, 0, GL_RGB16I, mUseRX, mUseRY, 0, GL_RGB,	GL_UNSIGNED_SHORT,src );  break;
      case DT_UCHAR4:   glTexImage2D ( GL_TEXTURE_2D, 0, GL_RGBA8,  mUseRX, mUseRY, 0, GL_RGBA, GL_UNSIGNED_BYTE, src );  break;
      case DT_USHORT:   glTexImage2D ( GL_TEXTURE_2D, 0, GL_R16F,   mUseRX, mUseRY, 0, GL_RED,  GL_UNSIGNED_SHORT,src );  break;
      case DT_INT:      glTexImage2D ( GL_TEXTURE_2D, 0, GL_R32F,   mUseRX, mUseRY, 0, GL_RED,  GL_UNSIGNED_INT,  src );  break;
      case DT_FLOAT:    glTexImage2D ( GL_TEXTURE_2D, 0, GL_R32F,   mUseRX, mUseRY, 0, GL_RED,  GL_FLOAT,         src);   break;
      case DT_FLOAT4:   glTexImage2D ( GL_TEXTURE_2D, 0, GL_RGBA32F,mUseRX, mUseRY, 0, GL_RGBA, GL_FLOAT,         src);   break;
      };

      gDataptrErr = (int) glGetError();
      if (gDataptrErr != GL_NO_ERROR) {
        glDeleteTextures ( 1, (GLuint*) &mGLID );
        mGLID = -1;
        return 0;
      }

      checkGL ( "glTexImage2D (DataPtr::Append)", false );

      // CUDA-GL interop with GL texture. (provides mGpu pointer w/o cuMemAlloc)
      #ifdef BUILD_CUDA
        if ( dest_flags & DT_CUINTEROP ) {
          // Get array from OpenGL ID
          cuCheck ( cuCtxSynchronize(), "sync", "", "", false );
          if ( mGrsc != 0 ) cuCheck ( cuGraphicsUnregisterResource ( mGrsc ), "DataPtr::Append", "cuGraphicsUnregisterResrc", "", false );
          cuCheck ( cuGraphicsGLRegisterImage( &mGrsc, (GLuint) mGLID, GL_TEXTURE_2D, CU_GRAPHICS_MAP_RESOURCE_FLAGS_NONE ), "DataPtr::Append", "cuGraphicsRegisterImage", "", false );
          // ready for DataPtr::Map and ::Unmap         
        }
      #endif
    }
    // OpenGL VBO
    else if ( dest_flags & DT_GLVBO ) {              
      if ( mGLID == -1 ) glGenBuffers ( 1, (GLuint*) &mGLID );               // GLID = VBO
      glBindBuffer ( GL_ARRAY_BUFFER, mGLID );
      glBufferData ( GL_ARRAY_BUFFER, new_size, src, GL_STATIC_DRAW );

      // CUDA-GL interop with GL VBO. (provides mGpu pointer w/o cuMemAlloc)
      #ifdef BUILD_CUDA          
        if ( dest_flags & DT_CUINTEROP ) {
          if ( mGrsc != 0 ) cuCheck ( cuGraphicsUnregisterResource ( mGrsc ), "DataPtr::Append", "cuGraphicsUnregisterResource", "", false );
          cuCheck ( cuGraphicsGLRegisterBuffer ( &mGrsc, mGLID, CU_GRAPHICS_REGISTER_FLAGS_NONE ), "DataPtr::Append", "cuGraphicsGLReg", "", false );    
          // ready for DataPtr::Map and ::Unmap
        }
      #endif
    }
  #endif
  #ifdef BUILD_CUDA
    if ( dest_flags & DT_CUMEM ) {        // CUDA Linear Memory
      cuCheck ( cuMemAlloc ( &newdat.mGpu, new_size ), "DataPtr::Append", "cuMemAlloc", "", false );
      if ( src != 0x0 ) {
        cuCheck ( cuMemcpyHtoD ( newdat.mGpu + old_size, src, added_size), "DataPtr::Append", "cuMemcpyHtoD", "", false);
      }
      if ( mGpu != 0x0 ) {
        cuCheck ( cuMemFree ( mGpu ), "DataPtr::Append", "cuMemFree", "", false);
      }
      mGpu = newdat.mGpu;
    }
  #endif

  return mSize;
}


bool DataPtr::Map()
{
  #ifdef BUILD_CUDA
    if ( mUseFlags & DT_CUINTEROP) { 

      if ( mUseFlags & DT_GLVBO) {
        // Map VBO with CUDA interop
        cuCheck(cuGraphicsMapResources(1, &mGrsc, 0), "DataPtr::Map", "cuGraphicsMapResrc", "", false);
        size_t sz = 0;
        cuCheck(cuGraphicsResourceGetMappedPointer(&mGpu, &sz, mGrsc), "DataPtr::Map", "cuGraphicsResrcGetMappedPtr", "", false);
        return true;
      }
      if (mUseFlags & DT_GLTEX) {
        // Map texture with CUDA interop
        cuCheck(cuGraphicsMapResources(1, &mGrsc, 0), "DataPtr::Append", "cuGraphicsMapResources", "", false);
        cuCheck(cuGraphicsSubResourceGetMappedArray(&mGarray, mGrsc, 0, 0), "DataPtr::Append", "cuGraphicsSubResourceGetMappedArray", "", false);

        // CUDA texture/surface interop - resource description
        CUDA_RESOURCE_DESC resDesc;
        memset(&resDesc, 0, sizeof(resDesc));
        resDesc.resType = CU_RESOURCE_TYPE_ARRAY;
        resDesc.res.array.hArray = mGarray;      // <---- CUDA 2D array
        resDesc.flags = 0;
        CUDA_TEXTURE_DESC texDesc;
        memset(&texDesc, 0, sizeof(texDesc));
        texDesc.filterMode = CU_TR_FILTER_MODE_LINEAR;    // filter mode
        // texDesc.filterMode = CU_TR_FILTER_MODE_POINT;
        switch (mUseType) {                // pixel format
        case DT_FLOAT: case DT_FLOAT3: case DT_FLOAT4: case DT_USHORT: case DT_INT: texDesc.flags = 0;  break;  // float 2D array
        case DT_UCHAR: case DT_UCHAR3: case DT_UCHAR4:    texDesc.flags = CU_TRSF_READ_AS_INTEGER; break;    // int 2D array
        };
        texDesc.addressMode[0] = CU_TR_ADDRESS_MODE_CLAMP;  // border mode
        texDesc.addressMode[1] = CU_TR_ADDRESS_MODE_CLAMP;
        texDesc.addressMode[2] = CU_TR_ADDRESS_MODE_CLAMP;

        cuCheck(cuTexObjectCreate(&mGtex, &resDesc, &texDesc, NULL), "DataPtr::Append", "cuTexObjectCreate", "", false);
        cuCheck(cuSurfObjectCreate(&mGsurf, &resDesc), "DataPtr::Append", "cuSurfObjectCreate", "", false);
        return true;
      }
    }
  #endif
  return false;
}

bool DataPtr::Unmap()
{
  #ifdef BUILD_CUDA
    if ( mUseFlags& DT_CUINTEROP ) {
      if ( mUseFlags & DT_GLVBO ) {
        cuCheck(cuGraphicsUnmapResources(1, &mGrsc, 0), "DataPtr::Unmap", "cuGraphicsUnmapResrc", "", false);
        return true;
      }
      if (mUseFlags & DT_GLTEX) {
        if (mGtex != -1) cuCheck(cuTexObjectDestroy(mGtex), "DataPtr::Append", "cuTexObjectDestroy", "", false);
        if (mGsurf != -1) cuCheck(cuSurfObjectDestroy(mGsurf), "DataPtr::Append", "cuSurfObjectDestroy", "", false);
        cuCheck(cuGraphicsUnmapResources(1, &mGrsc, 0), "DataPtr::Append", "cuGraphicsUnmapResrc", "", false);
        mGtex = -1;
        mGsurf = -1;
        return true;
      }
    }
  #endif            
  return false;
}


void DataPtr::Commit ()
{
  if (mCpu == 0) return;      // commit only makes sense if DT_CPU enabled
  int sz = mNum * mStride;    // only copy in-use elements
  if ( sz==0 ) return;  
  
  #ifdef BUILD_OPENGL
    if ( mUseFlags & DT_GLTEX && mGLID >= 0 ) {            // CPU -> OpenGL Texture
      glBindTexture ( GL_TEXTURE_2D, mGLID );      

      char* src = mCpu;
      switch (mUseType) {
      case DT_UCHAR:    glTexImage2D ( GL_TEXTURE_2D, 0, GL_R8,     mUseRX, mUseRY, 0, GL_RED,  GL_UNSIGNED_BYTE, src );  break;
      case DT_UCHAR3:   glTexImage2D ( GL_TEXTURE_2D, 0, GL_RGB8,   mUseRX, mUseRY, 0, GL_RGB,  GL_UNSIGNED_BYTE, src );  break; // <-- NOTE: GL_RGBA8 (4 chan) as GL_RGB8 (3 chan) not supported by CUDA interop
      case DT_USHORT3:  glTexImage2D ( GL_TEXTURE_2D, 0, GL_RGB16I, mUseRX, mUseRY, 0, GL_RGB,	GL_UNSIGNED_SHORT,src );  break;
      case DT_UCHAR4:   glTexImage2D ( GL_TEXTURE_2D, 0, GL_RGBA8,  mUseRX, mUseRY, 0, GL_RGBA, GL_UNSIGNED_BYTE, src );  break;
      case DT_USHORT:   glTexImage2D ( GL_TEXTURE_2D, 0, GL_R16F,   mUseRX, mUseRY, 0, GL_RED,  GL_UNSIGNED_SHORT,src );  break;
      case DT_INT:      glTexImage2D ( GL_TEXTURE_2D, 0, GL_R32F,   mUseRX, mUseRY, 0, GL_RED,  GL_UNSIGNED_INT,  src );  break;
      case DT_FLOAT:    glTexImage2D ( GL_TEXTURE_2D, 0, GL_R32F,   mUseRX, mUseRY, 0, GL_RED,  GL_FLOAT,         src);   break;
      case DT_FLOAT4:   glTexImage2D ( GL_TEXTURE_2D, 0, GL_RGBA32F,mUseRX, mUseRY, 0, GL_RGBA, GL_FLOAT,         src);   break;
      };

      checkGL ("glTexImage2D (DataPtr::Commit)", false);
	  #ifdef BUILD_CUDA
        if (mUseFlags & DT_CUINTEROP) {
          // CUDA-GL Interop
          Map();
          cuCheck(cuMemcpyHtoD(mGpu, mCpu, sz), "DataPtr::Commit", "cuMemcpyHtoD", "", false);          
          Unmap();
          return;
        }
	  #endif
    }
    if ( mUseFlags & DT_GLVBO && mGLID >= 0) {            // CPU -> OpenGL VBO
      // OpenGL VBO      
      glBindBuffer ( GL_ARRAY_BUFFER, mGLID );
      glBufferData ( GL_ARRAY_BUFFER, sz, mCpu, GL_STATIC_DRAW );
      checkGL ("glBufferData (DataPtr::Commit)", false);      
      #ifdef BUILD_CUDA
        if (mUseFlags & DT_CUINTEROP) {
          // CUDA-GL Interop
          Map();
          cuCheck(cuMemcpyHtoD(mGpu, mCpu, sz), "DataPtr::Commit", "cuMemcpyHtoD", "", false);
          Unmap();
          return;
        }
      #endif
    }
  #endif
  #ifdef BUILD_CUDA
    if ( mUseFlags & DT_CUMEM ) {          // CPU -> CUDA linear mem
      cuCheck ( cuMemcpyHtoD ( mGpu, mCpu, sz), "DataPtr::Commit", "cuMemcpyHtoD", "", false );  // CUDA Linear memory
    }
  #endif
}


void DataPtr::Retrieve ()
{
  if ( mCpu == 0 ) {
    ReallocateCPU ( 0, mSize );        // ensure space exists on cpu
  }

  #ifdef BUILD_OPENGL
    if ( mUseFlags & DT_GLTEX && mGLID >= 0 ) {      // OpenGL Texture -> CPU

      int w, h;
      glBindTexture(GL_TEXTURE_2D, mGLID );

      #ifdef __ANDROID__
        w = mUseRX;
        h = mUseRY;
      #else
        glGetTexLevelParameteriv( GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &w );
        glGetTexLevelParameteriv( GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &h );
      #endif

      if (mFBO==-1) glGenFramebuffers (1, (GLuint*) &mFBO);
      glBindFramebuffer ( GL_FRAMEBUFFER, mFBO);
      glFramebufferTexture2D (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mGLID, 0);
      GLenum status = glCheckFramebufferStatus (GL_FRAMEBUFFER);
      if (status != GL_FRAMEBUFFER_COMPLETE)   {
        dbgprintf ( "ERROR: Binding frame buffer for texture read pixels.\n" );
        return;
      }
      switch (mUseType) {
      case DT_UCHAR:  glReadPixels(0, 0, w, h, GL_RED, GL_UNSIGNED_BYTE, mCpu );    break;
      case DT_UCHAR3:  glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, mCpu );    break;
	    case DT_USHORT3: glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_SHORT, mCpu );		break;
      case DT_UCHAR4:  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, mCpu );    break;
      case DT_USHORT: glReadPixels(0, 0, w, h, GL_RED, GL_UNSIGNED_SHORT, mCpu );    break;
      case DT_FLOAT:  glReadPixels(0, 0, w, h, GL_RED,  GL_FLOAT, mCpu );        break;
      case DT_FLOAT4:  glReadPixels(0, 0, w, h, GL_RGBA, GL_FLOAT, mCpu );        break;
      };
      // unbind fbo
      glBindFramebuffer(GL_FRAMEBUFFER, 0);

      // Flip Y
      /*int pitch = w * 3;
      unsigned char* buf = (unsigned char*)malloc(pitch);
      for (int y = 0; y < h / 2; y++) {
        memcpy(buf, pixbuf + (y * pitch), pitch);
        memcpy(pixbuf + (y * pitch), pixbuf + ((h - y - 1) * pitch), pitch);
        memcpy(pixbuf + ((h - y - 1) * pitch), buf, pitch);
      }*/
    }

    if ( mUseFlags & DT_GLVBO ) {
      #ifdef BUILD_CUDA              // CUDA-GL Interop
        if (mUseFlags & DT_CUINTEROP) {
            Map();
            cuCheck(cuMemcpyDtoH(mCpu, mGpu, mSize), "DataPtr::Retrieve", "cuMemcpyDtoH", "DT_GLVBO", false);      // cuda-interop
            Unmap();
        }
      #endif
    }
  #endif
  #ifdef BUILD_CUDA
    if ( mUseFlags & DT_CUMEM ) {        // CUDA linear mem
      cuCheck ( cuMemcpyDtoH ( mCpu, mGpu, mSize ), "DataPtr::Retrieve", "cuMemcpyDtoH", "DT_CUMEM", false );
    }
  #endif
}

void DataPtr::Copy ( DataPtr* src )
{
  // full copy of data
  // - only CPU copies supported

  if (src->mCpu==0x0) {
    src->Retrieve(); 
  }
  ResizeCPU ( src->mSize );

  memcpy ( mCpu, src->mCpu, mSize );
  
  mUseFlags = src->mUseFlags;
  mUseRX = src->mUseRX;
  mUseRY = src->mUseRY;
  mUseRZ = src->mUseRZ;
  mUseType = src->mUseType;  

  mNum = src->mNum;
  mMax = src->mMax;
  mStride = src->mStride;
}


void DataPtr::CopyTo ( DataPtr* dest, uchar dest_flags )
{
  if ( mSize != dest->mSize ) {
    dbgprintf ( "ERROR: CopyTo sizes don't match.\n" );
    exit(-11);
  }
  if ( (mUseFlags & DT_CPU) && (dest_flags & DT_CPU) ) {
    memcpy ( dest->mCpu, mCpu, mSize );
  }

  if (dest_flags & DT_CUMEM) {

    if (mUseFlags & DT_CUINTEROP) {
        #ifdef BUILD_CUDA
        if ( mUseFlags & DT_GLTEX || mUseFlags & DT_GLVBO ) {
            // src cuda interop, dest in cuda linear mem
            Map();
            cuCheck(cuMemcpyDtoD(dest->mGpu, mGpu, mSize), "DataPtr::CopyTo", "cuMemcpyDtoD", "", false);    // also covers cuda-interop cases
            Unmap();
        }
        #endif
    } else {
        #ifdef BUILD_OPENGL
        if ( mUseFlags & DT_GLTEX || mUseFlags & DT_GLVBO ) {
            // src and dest are opengl
            dbgprintf("WARNING: CopyTo not yet supported for OpenGL. Not using CUINTEROP.\n");
        }
        #endif
        #ifdef BUILD_CUDA
        if (mUseFlags && DT_CUMEM) {
            // src and dest are cuda linear mem
            cuCheck(cuMemcpyDtoD(dest->mGpu, mGpu, mSize), "DataPtr::CopyTo", "cuMemcpyDtoD", "", false);    // also covers cuda-interop cases
        }
        #endif  
    }    
  }
}

void DataPtr::FillBuffer ( uchar v )
{
  if ( mUseFlags & DT_CPU ) {
    memset ( mCpu, v, mSize );
  }

  #ifdef BUILD_OPENGL
    if ( (mUseFlags & DT_GLTEX) || (mUseFlags & DT_GLVBO) ) {
      dbgprintf ( "WARNING: FillBuffer not yet supported for OpenGL\n" );
    }
  #endif
  #ifdef BUILD_CUDA
    if ( mUseFlags & DT_CUMEM ) {
      cuCheck ( cuMemsetD8 ( mGpu, v, mSize), "FillBuffer", "cuMemsetD8", "", false );    // also covers cuda-interop cases
    }
  #endif
}


