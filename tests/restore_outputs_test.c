#include "kcd_voxelgi.c"
#include <stdio.h>
#include "finish_d3d_test.h"
typedef HRESULT (WINAPI *mk_t)(IDXGIAdapter *, int, HMODULE, UINT, const D3D_FEATURE_LEVEL *, UINT, UINT, ID3D11Device **, D3D_FEATURE_LEVEL *, ID3D11DeviceContext **);
static BYTE base[4096];
int main(void)
{
    static const int RTN[] = { 1, 2, 0, 8, 7, 3 }, UAN[] = { 0, 1, 2, 0, 1, 5 }; ID3D11Device *d = NULL; ID3D11DeviceContext *c = NULL; D3D_FEATURE_LEVEL f; HRESULT h; int i, k, bad = 0; D3D11_TEXTURE2D_DESC t = { 320, 180, 1, 1, DXGI_FORMAT_R32_TYPELESS, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_DEPTH_STENCIL, 0, 0 };
    ID3D11Texture2D *z, *x[8], *y[8]; ID3D11ShaderResourceView *zs; ID3D11DepthStencilView *zd; ID3D11RenderTargetView *r[8]; ID3D11UnorderedAccessView *u[8]; D3D11_SHADER_RESOURCE_VIEW_DESC sd; D3D11_DEPTH_STENCIL_VIEW_DESC dd;
    InitializeCriticalSection(&g_lcs); InitializeCriticalSection(&g_cs); InitializeCriticalSection(&g_scs); GetFullPathNameW(L"t3.log", MAX_PATH, g_log_path, NULL);
    h = ((mk_t)(void *)GetProcAddress(LoadLibraryW(L"d3d11.dll"), "D3D11CreateDevice"))(NULL, 5, NULL, 0, NULL, 0, 7, &d, &f, &c); printf("WARP %08lx level %x\n", h, f); if (h) return 1;
    ID3D11Device_CreateTexture2D(d, &t, NULL, &z); memset(&sd, 0, sizeof sd); sd.Format = DXGI_FORMAT_R32_FLOAT; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1; ID3D11Device_CreateShaderResourceView(d, (ID3D11Resource *)z, &sd, &zs);
    memset(&dd, 0, sizeof dd); dd.Format = DXGI_FORMAT_D32_FLOAT; dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D; ID3D11Device_CreateDepthStencilView(d, (ID3D11Resource *)z, &dd, &zd);
    t.Format = DXGI_FORMAT_R32_FLOAT; t.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_UNORDERED_ACCESS; for (i = 0; i < 8; i++) { ID3D11Device_CreateTexture2D(d, &t, NULL, &x[i]); ID3D11Device_CreateRenderTargetView(d, (ID3D11Resource *)x[i], NULL, &r[i]); ID3D11Device_CreateTexture2D(d, &t, NULL, &y[i]); ID3D11Device_CreateUnorderedAccessView(d, (ID3D11Resource *)y[i], NULL, &u[i]); }
    g_base = base; g_at[A_DEPTHSRV] = 64; *(ID3D11ShaderResourceView **)(void *)(base + 64) = zs;
    for (k = 0; k < 6; k++) {
        ID3D11RenderTargetView *r2[8]; ID3D11UnorderedAccessView *u2[8]; ID3D11DepthStencilView *z2; int ok, n = RTN[k], m = UAN[k], e = 0; UINT kp[8]; for (i = 0; i < 8; i++) kp[i] = (UINT)-1;
        ID3D11DeviceContext_ClearState(c); if (m) ID3D11DeviceContext_OMSetRenderTargetsAndUnorderedAccessViews(c, n, r, zd, n, m, u + n, kp); else ID3D11DeviceContext_OMSetRenderTargets(c, n, r, zd);
        ok = ssr_pyramid(); ID3D11DeviceContext_OMGetRenderTargetsAndUnorderedAccessViews(c, 8, r2, &z2, 0, 8, u2);
        for (i = 0; i < 8; i++) { if (r2[i] != (i < n ? r[i] : NULL)) e++; if (u2[i] != (i >= n && i < n + m ? u[i] : NULL)) e++; if (r2[i]) ID3D11RenderTargetView_Release(r2[i]); if (u2[i]) ID3D11UnorderedAccessView_Release(u2[i]); } if (z2 != zd) e++; if (z2) ID3D11DepthStencilView_Release(z2);
        printf("targets %d, UAVs %d: pyramid %d, wrong places %d\n", n, m, ok, e); bad += e || !ok; }
    ID3D11DeviceContext_ClearState(c); ID3D11DeviceContext_Flush(c); ID3D11RenderTargetView_AddRef(r[0]); i = (int)ID3D11RenderTargetView_Release(r[0]); ID3D11UnorderedAccessView_AddRef(u[2]); k = (int)ID3D11UnorderedAccessView_Release(u[2]);
    printf("references left on target 0: %d, on UAV 2: %d (1 = none lost)\nRESULT %s\n", i, k, bad || i != 1 || k != 1 ? "BAD" : "OK");
    if (fflush(stdout)) return 1;
    finish_test(bad || i != 1 || k != 1);
    return 1;
}
