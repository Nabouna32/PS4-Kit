// SPDX-License-Identifier: MIT
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

static_assert(GLM_VERSION_MAJOR == 1 && GLM_VERSION_MINOR == 0 && GLM_VERSION_PATCH == 3);

int main()
{
    const auto model = glm::translate(glm::mat4(1.f), glm::vec3(3.f, 2.f, 1.f));
    const auto point = model * glm::vec4(0.f, 0.f, 0.f, 1.f);
    const auto rotation = glm::quat(1.f, 0.f, 0.f, 0.f);
    return point == glm::vec4(3.f, 2.f, 1.f, 1.f) && glm::length(rotation) == 1.f ? 0 : 1;
}
