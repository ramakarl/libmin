//--------------------------------------------------
//
// GX: Low-level Rendering Library
// 
// Quanta Sciences (c) 2023
// Rama Hoetzlein
//
// ver 1.0. 9/9/2023
// GX is a greatly improved 2D drawing library for OpenGL 3.0 core profile.
// - supports OpenGL ES, GL3.0 core profile for mobile & desktop
// - correct drawing overlap regardless of call order (not tied to sets)
// - stream oriented. draw functions in any order.
// - call optimized. multiple similar calls are automatically batched into 1 draw call.
// - single buffer. only one GPU buffer transfer for all draw calls.
// - memory efficient transfers for dynamic draw. vertices are compact 24 bytes.
// - shader efficient. 2D fragment shader is just: outclr = imgclr * vertclr
// - supports drawing of many images.
// - profiling. debug mode shows # draw calls, vert count, and memory usage.
// - easy to develop. draw functions declared only once (unlike nv_gui).
// - useful draw functions. lines, boxes, fills, text, cirlces, etc.
//
//--------------------------------------------------


#ifndef DEF_GX
    #define DEF_GX
    
    #include "gxlib_types.h"    
    #include "camera3d.h"    

    #ifdef BUILD_IMAGE
      #include "imagex.h"
    #else
      // temporary, dumy ImageX
      class ImageX {
      public:
        bool  isEmpty() { return true; }
        int   getGLID() { return 0; }
        int   xres, yres;
        char* pix;
      };
    #endif

    struct RenderTarget {
      RenderTarget() { width=0; height=0; }

      void Update ( Vec4F v, Vec4F r, float scalar = 1.0) 
      {
        model_mtx.Identity();          
        proj_mtx.Identity();
        proj_mtx.Scale ( 2.0f, 2.0f, 1.0 );
        proj_mtx.PostTranslate ( Vec3F(-scalar, -scalar, 0) );
        view_mtx.Identity();
        view_mtx.Scale (scalar / (v.z-v.x), scalar / (v.w-v.y), 1);
        view_mtx.PreTranslate ( Vec3F(-v.x, -v.y, 0.f) );

        view = v;
        region = r;        
      };
    
      int   width, height;
      Vec4F view;
      Vec4F region;

      Matrix4F model_mtx, view_mtx, proj_mtx;

      Vec4F fullview;
      Vec4F outSz;
      Vec2I outRes;
      Vec2I tileres;
      Vec2I tilecnt;
      Vec2I subtile;
      int   ppi;
      bool  printing;      
    };
    
    // GX Library
    namespace glib {

    // 2D Interface Functions
    GXAPI bool init2D ( std::string fontName, bool debug = false ); 
    GXAPI void setViewRegion(Vec4F r); 
    GXAPI void debug2D ( bool tf );    
    GXAPI void clear2D ();    
    GXAPI void destroy2D();
    GXAPI void start2D ( int w, int h, bool bStatic = false );    
    GXAPI void setview2D ( int w, int h );
    GXAPI void setview2D ( int w, int h, Vec4F view, Vec4F region, Matrix4F& model, Matrix4F& viewmtx, Matrix4F& projmtx );        
    GXAPI void setMatrices ( Matrix4F& model, Matrix4F& view, Matrix4F& proj, int s=-1 );        
    GXAPI Vec4F getView();
    GXAPI Vec4F getRegion();
    GXAPI void setTextDevice ( float pix_per_pnt, float base_pnt );
    GXAPI void setTextAspect ( float a );
    GXAPI bool setTextFont ( std::string name );
    GXAPI void setTextSz ( float hgt, float kern=0);
    GXAPI void setTextPnts ( float hgt_pnt, float kern=0, float pntToWorld=1.0 );
    GXAPI float getPntToWorld ( RenderTarget& rt );
    GXAPI Vec2F getPixToWorld ( RenderTarget& rt );
    GXAPI Vec4F getTextDim(char mode, float sz, std::string msg);
    GXAPI void end2D ();    
    GXAPI void drawLine ( Vec2F a, Vec2F b, Vec4F clr );    
    GXAPI void drawRect ( Vec2F a, Vec2F b, Vec4F clr );    
    GXAPI void drawFill ( Vec2F a, Vec2F b, Vec4F clr );
    GXAPI void drawLineThick ( Vec2F a, Vec2F b, float thickness, Vec4F clr);
    GXAPI void drawRectThick ( Vec2F a, Vec2F b, float thickness, Vec4F clr );
    GXAPI void drawRoundedRect (Vec2F a, Vec2F b, Vec4F clr, float radius=10);
    GXAPI void drawRoundedFill (Vec2F a, Vec2F b, Vec4F clr, float radius=10);
    GXAPI void drawGradient ( Vec2F a, Vec2F b, Vec4F c0, Vec4F c1, Vec4F c2, Vec4F c3 );
    GXAPI void drawCircle ( Vec2F a, float r, Vec4F clr  );
    GXAPI void drawCircleFill (Vec2F a, float r, Vec4F clr);
    GXAPI void drawImg(ImageX* img, Vec2F a, Vec2F b, Vec4F clr);
    GXAPI void drawImg(int glid, Vec2F a, Vec2F b, Vec4F clr);
    GXAPI void drawText ( Vec2F a, std::string msg, Vec4F clr );    
    
    // 3D Interface
    GXAPI void start3D ( Camera3D* cam, bool bStatic = false );
    GXAPI void setMaterial ( Vec3F Ka, Vec3F Kd, Vec3F Ks, float Ns, float Tf);
    GXAPI void setLight3D ( Vec3F pos, Vec4F clr );
    GXAPI void setView3D ( Camera3D* cam );    
    GXAPI void setEnvmap3D(ImageX* img);
    GXAPI void end3D ();    
    GXAPI void drawLine3D ( Vec3F a, Vec3F b, Vec4F clr );
    GXAPI void drawLineDotted3D ( Vec3F a, Vec3F b, Vec4F clr, int segs=10 );
    GXAPI void drawCircle3D ( Vec3F p1, float r, Vec4F clr  );
    GXAPI void drawCircle3D ( Vec3F p1, Vec3F p2, float r, Vec4F clr  );
    GXAPI void drawBox3D (Vec3F p, Vec3F q, Vec4F clr );
    GXAPI void drawBox3D (Vec3F p, Vec3F q, Vec4F clr, Matrix4F& xform );
    GXAPI void drawBoxDotted3D (Vec3F p, Vec3F q, Vec4F clr, int segs=10 );
    GXAPI void drawTri3D( Vec3F a, Vec3F b, Vec3F c, Vec3F n, Vec4F clr, bool solid=false);
    GXAPI void drawFace3D( Vec3F a, Vec3F b, Vec3F c, Vec3F d, Vec3F n, Vec4F clr, bool solid=false);
    GXAPI void drawText3D ( Vec3F a, float sz, char* msg, Vec4F clr  );
    GXAPI void drawCube3D (Vec3F a, Vec3F b, Vec4F clr );
    GXAPI void drawSphere3D (Vec3F p, float r, Vec4F clr, bool solid=true);    
    GXAPI void selfStartDraw3D ( Camera3D* cam );
    GXAPI void selfSetModel3D (Matrix4F& model);
    GXAPI void selfSetLight3D ( Vec3F pos, Vec4F clr );
    GXAPI void selfSetTexture ( int glid=-1 );
    GXAPI void selfSetMaterial ( Vec3F Ka, Vec3F Kd, Vec3F Ks, float Ns, float Tf);
    GXAPI void selfSetModelMtx ( Matrix4F& mtx );
    GXAPI void selfEndDraw3D ();
    
    GXAPI void drawAll ();  

    typedef std::map<std::string, gxFont>   gxFontMap_t;

    class GXAPI gxLib {
    public:
        gxLib ();

        // initialization 
        void        createShader2D (bool debug);
        void        createShader3D (bool debug);
        void        destroy ();

        // building geometry
        gxSet*      addSet ( char st, bool bStatic=false );        
        gxSet*      getCurrSet ()      {return (m_curr_set < m_sets.size()) ? &m_sets[m_curr_set] : 0x0;}
        gxSet*      getSet (int set)   {return (set < m_sets.size()) ? &m_sets[set] : 0x0;}
        void        resetSet ( gxSet* s );
        float       getTextAspect()    {return m_sets[m_curr_set].text_aspect; }        
        void        clearSet (int set);
        void        clearSets ();
        void        destroySets();
        void        expandSet ( gxSet* s, uchar typ, uchar prim, int64_t add_bytes );
        void        attachPrim ( gxSet* s, uchar typ, uchar prim );
        void        finishPrim ( gxSet* s );
        void        updateVBO(gxSet* s);
        gxVert*     allocGeom2D (int vert_cnt, uchar prim );        
        gxVert3D*   allocGeom3D (int vert_cnt, uchar prim );  
        gxVert*     allocImg2D(int vert_cnt, uchar prim, int img_id );
        gxVert3D*   allocGeom3D(int cnt, uchar prim, int img_id );          // with image (texture)                
        
        void        reload ();        

        // fonts
        bool        loadFont ( gxFont* font, std::string fontName );        
        bool        getFont ( std::string fontName, gxFont*& font );
        gxFont*     getCurrFont ()  { return m_curr_font; }

        // rendering 
        void        drawSet ( int g );
        void        drawSets ();
        
        // member vars
        int         m_Xres, m_Yres;        
        Vec4F       m_View, m_Region;

        // primitive sets
        std::vector<gxSet>    m_sets;
        
        int         m_curr_set;                 // current set
        uchar       m_curr_type;                // types: 'I' (Image), 'i' (gxImg/font), 'x' (none)        
        uchar       m_curr_prim;                // prims: PRIM_POINTS, PRIM_LINES, PRIM_TRI, PRIM_IMGS
        uint64_t    m_curr_imgid;
        int         m_curr_num;

        // text drawing
        gxFontMap_t m_fonts;
        gxFont*     m_curr_font;
        float		    m_text_hgt, m_text_kern;    // pnt units (eg. 10pt font)
        float       m_text_world_per_pnt;        
        int         m_white_tex;                // 1x1 white texture (default)
        
        float       m_PixPerPnt;                // device specific
        float       m_BasePnt;                  // device specific

        // opengl
        int		      mSH[S_MAX];					    // shaders
        int         mVS[S_MAX];
        int         mFS[S_MAX];
		    int		      mPARAM[S_MAX][SP_MAX];      // shader params
        int         mVAO;                       // VAO

        // sin/cos tables
        float       cos_table[36001];
        float       sin_table[36001];

        bool        m_debug;

    };
    
    // Global singleton
    extern GXAPI glib::gxLib   gx;

    };
    


#endif
