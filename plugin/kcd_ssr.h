#ifndef KCD_SSR_H
#define KCD_SSR_H
/* The two reflection passes share t0..2, u0 and b0, and dispatch 8x8 groups.
 * Each caller keeps its own resources, shader variants and binding slots. */
#include "kcd_om.h"

typedef struct {
    KcdOmState om;
    ID3D11ComputeShader *shader;
    ID3D11ClassInstance *classes[D3D11_SHADER_MAX_INTERFACES];
    UINT count;
    ID3D11ShaderResourceView *srv[3];
    ID3D11UnorderedAccessView *uav;
    ID3D11Buffer *cb;
} KcdSsrState;

static inline void kcd_ssr_begin(ID3D11DeviceContext *c, KcdSsrState *s)
{
    memset(s, 0, sizeof *s);
    kcd_om_save(c->lpVtbl, c, &s->om);
    ID3D11DeviceContext_OMSetRenderTargets(c, 0, NULL, NULL);
    s->count = D3D11_SHADER_MAX_INTERFACES;
    ID3D11DeviceContext_CSGetShader(c, &s->shader, s->classes, &s->count);
    ID3D11DeviceContext_CSGetShaderResources(c, 0, 3, s->srv);
    ID3D11DeviceContext_CSGetUnorderedAccessViews(c, 0, 1, &s->uav);
    ID3D11DeviceContext_CSGetConstantBuffers(c, 0, 1, &s->cb);
}

static inline void kcd_ssr_dispatch(ID3D11DeviceContext *c, ID3D11ComputeShader *shader,
    ID3D11ShaderResourceView *a, ID3D11ShaderResourceView *b, ID3D11ShaderResourceView *z,
    ID3D11UnorderedAccessView *out, UINT w, UINT h)
{
    UINT keep = ~0u;
    ID3D11ShaderResourceView *none[3] = {0}, *in[3] = {a, b, z};
    ID3D11DeviceContext_CSSetShaderResources(c, 0, 3, none);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(c, 0, 1, &out, &keep);
    ID3D11DeviceContext_CSSetShaderResources(c, 0, 3, in);
    ID3D11DeviceContext_CSSetShader(c, shader, NULL, 0);
    ID3D11DeviceContext_Dispatch(c, (w + 7) / 8, (h + 7) / 8, 1);
}

static inline void kcd_ssr_pyramid(ID3D11DeviceContext *c, UINT w, UINT h, UINT levels,
    ID3D11ComputeShader *copy, ID3D11ComputeShader *half, ID3D11ShaderResourceView *depth,
    ID3D11ShaderResourceView *const *mips, ID3D11UnorderedAccessView *const *outputs)
{
    w = (w + 63) & ~63u;
    h = (h + 63) & ~63u;
    for (UINT i = 0; i < levels; ++i)
        kcd_ssr_dispatch(c, i ? half : copy, i ? mips[i - 1] : depth,
                         NULL, NULL, outputs[i], w >> i, h >> i);
}

static inline void kcd_ssr_end(ID3D11DeviceContext *c, KcdSsrState *s)
{
    UINT keep = ~0u;
    ID3D11UnorderedAccessView *none = NULL;
    ID3D11DeviceContext_CSSetUnorderedAccessViews(c, 0, 1, &none, &keep);
    ID3D11DeviceContext_CSSetShaderResources(c, 0, 3, s->srv);
    if (s->uav) ID3D11DeviceContext_CSSetUnorderedAccessViews(c, 0, 1, &s->uav, &keep);
    ID3D11DeviceContext_CSSetConstantBuffers(c, 0, 1, &s->cb);
    ID3D11DeviceContext_CSSetShader(c, s->shader, s->count ? s->classes : NULL, s->count);
    kcd_om_restore(c->lpVtbl, c, &s->om);
    kcd_om_release(&s->om);
    if (s->shader) ID3D11ComputeShader_Release(s->shader);
    for (UINT i = 0; i < s->count; ++i)
        if (s->classes[i]) ID3D11ClassInstance_Release(s->classes[i]);
    for (UINT i = 0; i < 3; ++i)
        if (s->srv[i]) ID3D11ShaderResourceView_Release(s->srv[i]);
    if (s->uav) ID3D11UnorderedAccessView_Release(s->uav);
    if (s->cb) ID3D11Buffer_Release(s->cb);
}
#endif
