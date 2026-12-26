#ifndef VIDEO_D3D11_H
#define VIDEO_D3D11_H
#include "video.h"
#include "hdart.h"
#include <d3d11.h>
ID3D11ShaderResourceView *hdgpu_draw(ID3D11Device *dev, ID3D11DeviceContext *ctx, ID3D11ShaderResourceView *frame, ID3D11ShaderResourceView *pal);     /* NULL: use the filter */
double hdgpu_ms(void); int hdgpu_pages(void);
#endif
