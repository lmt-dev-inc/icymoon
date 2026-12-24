#include <im3e/utils/ray.h>

#include <im3e/test_utils/glm.h>
#include <im3e/test_utils/test_utils.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <array>

using namespace im3e;

TEST(RayTest, createRayFromNdc)
{
    // With the identity, the ray stays in NDC. Depth is reversed: it starts at 1, the near plane, and goes towards 0.
    const auto ray = createRayFromNdc(glm::identity<glm::mat4>(), glm::vec2{0.0F, 0.0F});
    EXPECT_THAT(ray.origin, FloatEq(glm::vec3{0.0F, 0.0F, 1.0F}));
    EXPECT_THAT(ray.direction, FloatEq(glm::vec3{0.0F, 0.0F, -1.0F}));
}

TEST(RayTest, createRayFromNdc_orthographic)
{
    // Without perspective, rays are parallel, and their origin follows the scale and translation of the matrix:
    const auto inverseProjection = glm::translate(glm::identity<glm::mat4>(), glm::vec3{10.0F, 20.0F, 30.0F}) *
                                   glm::scale(glm::identity<glm::mat4>(), glm::vec3{2.0F, 3.0F, 4.0F});

    const auto ray = createRayFromNdc(inverseProjection, glm::vec2{0.5F, -1.0F});
    EXPECT_THAT(ray.origin, FloatEq(glm::vec3{11.0F, 17.0F, 34.0F}));
    EXPECT_THAT(ray.direction, FloatEq(glm::vec3{0.0F, 0.0F, -1.0F}));
}

TEST(RayTest, createRayFromNdc_infinitePerspective)
{
    // Projection with a 90 degrees field of view, an aspect ratio of 1, a near distance of 1 and an infinite far
    // distance. It transforms (x, y, z, 1) to the clip coordinates (x, -y, 1, -z), so its inverse transforms the clip
    // coordinates (x, y, z, w) to (x, -y, -w, z). Each line below is a column:
    constexpr glm::mat4 InverseProjection{
        glm::vec4{1.0F, 0.0F, 0.0F, 0.0F},
        glm::vec4{0.0F, -1.0F, 0.0F, 0.0F},
        glm::vec4{0.0F, 0.0F, 0.0F, 1.0F},
        glm::vec4{0.0F, 0.0F, -1.0F, 0.0F},
    };

    constexpr std::array NdcCorners{
        glm::vec2{-1.0F, -1.0F},
        glm::vec2{1.0F, -1.0F},
        glm::vec2{-1.0F, 1.0F},
        glm::vec2{1.0F, 1.0F},
    };
    for (const auto& ndcCorner : NdcCorners)
    {
        // y points down in NDC, but up in view space:
        const glm::vec3 expectedOrigin{ndcCorner.x, -ndcCorner.y, -1.0F};

        const auto ray = createRayFromNdc(InverseProjection, ndcCorner);
        EXPECT_THAT(ray.origin, FloatEq(expectedOrigin));
        EXPECT_THAT(ray.direction, FloatEq(glm::normalize(expectedOrigin)));
    }
}
