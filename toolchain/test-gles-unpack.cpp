// SPDX-License-Identifier: MIT
// Compilation witness with the exported GLES headers, not a PS4 execution.
#include <GLES3/gl3.h>
#include <ps4-kit/plane_upload.h>

static_assert(ps4kit::GlesUnpackScope::Alignment==GL_UNPACK_ALIGNMENT);
static_assert(ps4kit::GlesUnpackScope::RowLength==GL_UNPACK_ROW_LENGTH);

bool prepareUpload()
{
    ps4kit::GlesUnpackScope scope(glGetIntegerv,glPixelStorei,true,1,0);
    return scope && scope.set(4,8);
}
