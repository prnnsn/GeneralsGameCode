// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>

#include "WW3D2/vertmaterial.h"
#include "WWLib/ref_ptr.h"

TEST(VertexMaterial, PreservesLegacyMaterialCrc)
{
    static_assert(MeshBuilderClass::MAX_STAGES == 2 || MeshBuilderClass::MAX_STAGES == 8);
    // Reference CRCs use the legacy D3DMATERIAL8 bytes and the title's UV-stage array.
    constexpr auto defaultCrc = MeshBuilderClass::MAX_STAGES == 2 ? 0xfb95a0cfUL : 0x1af03e4bUL;
    constexpr auto authoredCrc = MeshBuilderClass::MAX_STAGES == 2 ? 0x53b997c1UL : 0xbe7d2485UL;

    RefCountPtr<VertexMaterialClass> material;
    material.Assign_No_Add_Ref(NEW_REF(VertexMaterialClass, ()));
    EXPECT_EQ(material->Get_CRC(), defaultCrc);

    material->Set_Diffuse(0.25f, 0.5f, 0.75f);
    material->Set_Opacity(0.625f);
    material->Set_Ambient(0.125f, 0.375f, 0.875f);
    material->Set_Specular(0.5f, 0.25f, 0.125f);
    material->Set_Emissive(0.875f, 0.75f, 0.375f);
    material->Set_Shininess(15.5f);
    material->Set_Flag(VertexMaterialClass::DEPTH_CUE_TO_ALPHA, true);
    material->Set_Diffuse_Color_Source(VertexMaterialClass::COLOR1);
    material->Set_Ambient_Color_Source(VertexMaterialClass::COLOR2);
    material->Set_Emissive_Color_Source(VertexMaterialClass::COLOR1);
    material->Set_UV_Source(0, 1);
    material->Set_UV_Source(1, 0);
    material->Set_Lighting(true);
    EXPECT_EQ(material->Get_CRC(), authoredCrc);

    RefCountPtr<VertexMaterialClass> copied;
    copied.Assign_No_Add_Ref(NEW_REF(VertexMaterialClass, (*material)));
    EXPECT_EQ(copied->Get_CRC(), authoredCrc);

    RefCountPtr<VertexMaterialClass> assigned;
    assigned.Assign_No_Add_Ref(NEW_REF(VertexMaterialClass, ()));
    *assigned = *material;
    EXPECT_EQ(assigned->Get_CRC(), authoredCrc);
}
