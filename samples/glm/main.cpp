// SPDX-License-Identifier: MIT
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>

static_assert(GLM_VERSION_MAJOR == 1 && GLM_VERSION_MINOR == 0 && GLM_VERSION_PATCH == 3);

int main()
{
    const auto model = glm::translate(glm::mat4(1.f), glm::vec3(3.f, 2.f, 1.f));
    const auto point = model * glm::vec4(0.f, 0.f, 0.f, 1.f);
    const auto rotation = glm::quat(1.f, 0.f, 0.f, 0.f);
    const auto projection = glm::frustum(-1.f, 1.f, -1.f, 1.f, 1.5f, 10.f);
    const auto rotated = glm::rotate(glm::mat4(1.f), glm::radians(90.f), glm::vec3(0.f, 0.f, 1.f))
                         * glm::vec4(1.f, 0.f, 0.f, 1.f);
    return point == glm::vec4(3.f, 2.f, 1.f, 1.f) && glm::length(rotation) == 1.f &&
           std::abs(rotated.x) < 0.00001f && std::abs(rotated.y - 1.f) < 0.00001f &&
           glm::value_ptr(projection)[0] == 1.5f ? 0 : 1;
}
