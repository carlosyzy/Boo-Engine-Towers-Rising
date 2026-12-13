#version 450
#extension GL_ARB_separate_shader_objects : enable

//采样器
layout(binding = 1) uniform sampler2D baseTexture;
//输入属性
layout(location = 0) in vec2 uv;  // 输入UV坐标
layout(location = 1) in vec4 color;  // 输入颜色
layout(location = 2) in vec4 atlasSourceRect; // 图集原尺寸偏移量和大小
layout(location = 3) in vec4 atlasColorRect; // 图集裁减尺寸偏移量和大小

//输出属性
layout(location = 0) out vec4 outColor;
vec4 textureSampleUI() {
    // 在未裁剪画布中排版，再映射到图集；透明裁剪区域之外不采样其他帧。
    vec2 sourceUV = atlasSourceRect.xy + atlasSourceRect.zw * uv;
    vec2 colorStart = atlasColorRect.xy;
    vec2 colorEnd = colorStart + atlasColorRect.zw;
    //any(bvec) → bool  只要向量里有任意一个分量为 true，就返回 true（逻辑或归约）。对应的还有 all（全部为真才真）。
    //lessThan(vec, vec) → bvec  逐分量做 < 比较，返回布尔向量。
    //greaterThan(vec, vec) → bvec  逐分量做 > 比较，返回布尔向量。
    if (any(lessThan(sourceUV, colorStart)) || any(greaterThan(sourceUV, colorEnd))) {
        return vec4(0.0);
    }
    // 将线性采样限制在帧的像素中心内，避免帧边缘混入相邻内容。
    // vec2 halfTexel = 0.5 / vec2(textureSize(baseTexture, 0));
    // vec2 sampleUV = clamp(sourceUV, colorStart + halfTexel, colorEnd - halfTexel);
    return texture(baseTexture, sourceUV);
}

void main() {
    vec4 baseColor=vec4(1.0,1.0,1.0,1.0);
    baseColor *= color; // 合并颜色
    vec4 textureColor = textureSampleUI();
    baseColor *= textureColor; // 合并颜色
    outColor = baseColor;
}
