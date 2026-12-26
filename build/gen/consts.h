#ifndef D3DERR_OUTOFVIDEOMEMORY
#define D3DERR_OUTOFVIDEOMEMORY ((long)(0x88760000u|380))
#endif
#ifndef D3DERR_WRONGTEXTUREFORMAT
#define D3DERR_WRONGTEXTUREFORMAT ((long)(0x88760000u|2072))
#endif
#ifndef D3DERR_UNSUPPORTEDCOLOROPERATION
#define D3DERR_UNSUPPORTEDCOLOROPERATION ((long)(0x88760000u|2073))
#endif
#ifndef D3DERR_UNSUPPORTEDCOLORARG
#define D3DERR_UNSUPPORTEDCOLORARG ((long)(0x88760000u|2074))
#endif
#ifndef D3DERR_UNSUPPORTEDALPHAOPERATION
#define D3DERR_UNSUPPORTEDALPHAOPERATION ((long)(0x88760000u|2075))
#endif
#ifndef D3DERR_UNSUPPORTEDALPHAARG
#define D3DERR_UNSUPPORTEDALPHAARG ((long)(0x88760000u|2076))
#endif
#ifndef D3DERR_TOOMANYOPERATIONS
#define D3DERR_TOOMANYOPERATIONS ((long)(0x88760000u|2077))
#endif
#ifndef D3DERR_CONFLICTINGTEXTUREFILTER
#define D3DERR_CONFLICTINGTEXTUREFILTER ((long)(0x88760000u|2078))
#endif
#ifndef D3DERR_UNSUPPORTEDFACTORVALUE
#define D3DERR_UNSUPPORTEDFACTORVALUE ((long)(0x88760000u|2079))
#endif
#ifndef D3DERR_CONFLICTINGRENDERSTATE
#define D3DERR_CONFLICTINGRENDERSTATE ((long)(0x88760000u|2081))
#endif
#ifndef D3DERR_UNSUPPORTEDTEXTUREFILTER
#define D3DERR_UNSUPPORTEDTEXTUREFILTER ((long)(0x88760000u|2082))
#endif
#ifndef D3DERR_CONFLICTINGTEXTUREPALETTE
#define D3DERR_CONFLICTINGTEXTUREPALETTE ((long)(0x88760000u|2086))
#endif
#ifndef D3DERR_DRIVERINTERNALERROR
#define D3DERR_DRIVERINTERNALERROR ((long)(0x88760000u|2087))
#endif
#ifndef D3DERR_NOTFOUND
#define D3DERR_NOTFOUND ((long)(0x88760000u|2150))
#endif
#ifndef D3DERR_MOREDATA
#define D3DERR_MOREDATA ((long)(0x88760000u|2151))
#endif
#ifndef D3DERR_DEVICELOST
#define D3DERR_DEVICELOST ((long)(0x88760000u|2152))
#endif
#ifndef D3DERR_DEVICENOTRESET
#define D3DERR_DEVICENOTRESET ((long)(0x88760000u|2153))
#endif
#ifndef D3DERR_NOTAVAILABLE
#define D3DERR_NOTAVAILABLE ((long)(0x88760000u|2154))
#endif
#ifndef D3DERR_INVALIDDEVICE
#define D3DERR_INVALIDDEVICE ((long)(0x88760000u|2155))
#endif
#ifndef D3DERR_INVALIDCALL
#define D3DERR_INVALIDCALL ((long)(0x88760000u|2156))
#endif
#define D3DMEM_VIDEO 1
#define GMEM_FIXED 0
#define CW_DEFAULT 0x9001F
#define I3DL2_CHAIN_I3DL2_REVERB 0
#define I3DL2_CHAIN_XTALK 1
#define LPWAVEFORMATEX struct tWAVEFORMATEX *
#define PLARGE_INTEGER LARGE_INTEGER *
#ifndef D3DVSD_STREAM
#define D3DVSD_STREAM(n) ((1UL<<29)|(n))
#define D3DVSD_REG(r,t) ((2UL<<29)|((unsigned long)(t)<<16)|(r))
#define D3DVSD_SKIP(n) ((2UL<<29)|0x10000000UL|((unsigned long)(n)<<16))
#define D3DVSD_END() 0xFFFFFFFFUL
#endif
#ifndef FAILED
#define FAILED(hr) (((long)(hr)) < 0)
#endif
#define D3DCOLOR_ARGB(a,r,g,b) ((unsigned long)((((a)&0xff)<<24)|(((r)&0xff)<<16)|(((g)&0xff)<<8)|((b)&0xff)))
#define CreateDirectory CreateDirectoryA
#define RemoveDirectory RemoveDirectoryA
#define DeleteFile DeleteFileA
#define MoveFile MoveFileA
#define FindFirstFile FindFirstFileA
#define FindNextFile FindNextFileA
#define GetFileAttributes GetFileAttributesA
#define GetFileAttributesEx GetFileAttributesExA
#define SetFileAttributes SetFileAttributesA
#define GlobalFree LocalFree
#define GlobalSize LocalSize
void __stdcall D3DVertexBuffer_MoveResourceMemory(void *, int); long __stdcall D3DXGetErrorStringA(long, char *, unsigned);
