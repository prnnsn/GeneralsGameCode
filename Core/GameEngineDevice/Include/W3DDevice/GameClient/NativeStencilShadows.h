// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GameClient/View.h"
#include "WW3D2/RenderBuffer.h"
#include "WW3D2/Renderer.h"
#include "WW3D2/dx8fvf.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"

inline void DrawNativeStencilQuad(unsigned color)
{
	// TheSuperHackers @feature Draw the stencil composite in tactical-view pixels.
	struct Vertex
	{
		float x, y, z, rhw;
		unsigned diffuse;
	};

	Int x, y;
	TheTacticalView->getOrigin(&x, &y);
	const float left = static_cast<float>(x) - 0.5f;
	const float top = static_cast<float>(y) - 0.5f;
	const float right = left + TheTacticalView->getWidth();
	const float bottom = top + TheTacticalView->getHeight();
	const Vertex quad[] = {
		{left, top, 0.0f, 1.0f, color}, {right, top, 0.0f, 1.0f, color},
		{left, bottom, 0.0f, 1.0f, color}, {right, bottom, 0.0f, 1.0f, color}
	};
	const unsigned short triangles[] = {0, 1, 2, 2, 1, 3};
	DynamicVBAccessClass vertices(BUFFER_TYPE_DYNAMIC_DX8, W3DFVF::TransformedPosition | W3DFVF::Diffuse, 4);
	DynamicIBAccessClass indices(BUFFER_TYPE_DYNAMIC_DX8, 6);
	if (!Renderer::Upload_Dynamic_Vertices(vertices, quad, sizeof(Vertex)) ||
		!Renderer::Upload_Dynamic_Indices(indices, triangles))
		return;

	Renderer::Set_Texture(0, nullptr);
	Renderer::Set_Texture(1, nullptr);
	Renderer::Set_Vertex_Buffer(vertices);
	Renderer::Set_Index_Buffer(indices, 0);
	Renderer::Draw_Triangles(0, 2, 0, 4);
}

template<typename DrawVolumes>
void RenderNativeStencilShadows(unsigned stencilShadowMask, unsigned shadowColor, DrawVolumes drawVolumes)
{
	// TheSuperHackers @feature Reuse the legacy silhouette and depth-pass volume
	// geometry with DX11 streaming buffers. Preserve the player occlusion bits.
	Matrix4x4 world;
	Renderer::Get_Transform(RenderTransform_World, world);
	const unsigned channels = Renderer::Get_Color_Write_Mask(Renderer::ColorWriteRGB | Renderer::ColorWriteAlpha);
	const unsigned occlusionMask = stencilShadowMask;
	Renderer::Set_Shader(ShaderClass::_PresetOpaqueSolidShader);
	Renderer::Set_Texture(0, nullptr);
	Renderer::Set_Texture(1, nullptr);
	Renderer::Set_Color_Write_Mask(0);
	Renderer::Set_Depth_Test(true);
	Renderer::Set_Depth_Write(false);
	Renderer::Set_Stencil_Enable(true);
	Renderer::Set_Stencil_Compare(occlusionMask == 0x80808080 ? Renderer::Compare::NotEqual : Renderer::Compare::GreaterEqual);
	Renderer::Set_Stencil_Reference(0x80);
	Renderer::Set_Stencil_Read_Mask(occlusionMask & 0xff);
	Renderer::Set_Stencil_Write_Mask(0xff);
	Renderer::Set_Stencil_Fail(Renderer::StencilOp::Keep);
	Renderer::Set_Stencil_Depth_Fail(Renderer::StencilOp::Keep);

	drawVolumes(Renderer::Cull::Clockwise, Renderer::StencilOp::IncrementWrap);
	drawVolumes(Renderer::Cull::CounterClockwise, Renderer::StencilOp::DecrementSaturate);

	Renderer::Set_Depth_Compare(Renderer::Compare::Always);
	Renderer::Set_Cull(Renderer::Cull::None);
	Renderer::Set_Color_Write_Mask(channels & Renderer::ColorWriteRGB);
	Renderer::Set_Blend_Enable(true);
	Renderer::Set_Source_Blend(Renderer::BlendFactor::DestColor);
	Renderer::Set_Destination_Blend(Renderer::BlendFactor::Zero);
	Renderer::Set_Stencil_Compare(Renderer::Compare::LessEqual);
	Renderer::Set_Stencil_Reference(1);
	Renderer::Set_Stencil_Read_Mask(~occlusionMask & 0xff);
	Renderer::Set_Stencil_Pass(Renderer::StencilOp::Keep);
	DrawNativeStencilQuad(shadowColor);

	Renderer::Set_Stencil_Enable(false);
	Renderer::Set_Blend_Enable(false);
	Renderer::Set_Color_Write_Mask(channels);
	Renderer::Set_Transform(RenderTransform_World, world);
	Renderer::Set_Shader(ShaderClass::_PresetOpaqueSolidShader);
}
