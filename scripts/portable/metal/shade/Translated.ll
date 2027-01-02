; The compute entry of the conductor's evaluation, for LLVM's SPIR-V back end. Clang names a Vulkan
; buffer in HLSL alone, so the entry that C++ cannot state is written here. It reads a question from
; the first buffer, writes its answer to the second, and copies the two albedo tables out of the
; third and the fourth. SPIR-V for shaders lets no pointer to a buffer stand in for one to a local.

@questions.name = private unnamed_addr constant [10 x i8] c"questions\00", align 1
@answers.name = private unnamed_addr constant [8 x i8] c"answers\00", align 1
@directional.name = private unnamed_addr constant [12 x i8] c"directional\00", align 1
@average.name = private unnamed_addr constant [8 x i8] c"average\00", align 1

declare i32 @llvm.spv.thread.id.i32(i32)
declare target("spirv.VulkanBuffer", [0 x float], 12, 1) @llvm.spv.resource.handlefrombinding.tspirv.VulkanBuffer_a0f32_12_1t(i32, i32, i32, i32, ptr)
declare ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1), i32)
declare spir_func void @v3dTrialEvaluate(float, float, float, float, float, float, float, float, float, float, float, ptr, ptr, ptr)

define void @shade() #0 {
  %questions = call target("spirv.VulkanBuffer", [0 x float], 12, 1) @llvm.spv.resource.handlefrombinding.tspirv.VulkanBuffer_a0f32_12_1t(i32 0, i32 0, i32 1, i32 0, ptr @questions.name)
  %answers = call target("spirv.VulkanBuffer", [0 x float], 12, 1) @llvm.spv.resource.handlefrombinding.tspirv.VulkanBuffer_a0f32_12_1t(i32 0, i32 1, i32 1, i32 0, ptr @answers.name)
  %directional = call target("spirv.VulkanBuffer", [0 x float], 12, 1) @llvm.spv.resource.handlefrombinding.tspirv.VulkanBuffer_a0f32_12_1t(i32 0, i32 2, i32 1, i32 0, ptr @directional.name)
  %average = call target("spirv.VulkanBuffer", [0 x float], 12, 1) @llvm.spv.resource.handlefrombinding.tspirv.VulkanBuffer_a0f32_12_1t(i32 0, i32 3, i32 1, i32 0, ptr @average.name)
  %directional.local = alloca [16 x float], align 4
  %average.local = alloca [4 x float], align 4
  %answer = alloca [4 x float], align 4
  %at = call i32 @llvm.spv.thread.id.i32(i32 0)
  ; LLVM 22 crashes on a store to a local array at a constant index of zero
  %zero = sub i32 %at, %at
  %question = mul i32 %at, 11
  %result = mul i32 %at, 4
  %directional.from.0 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 0)
  %directional.value.0 = load float, ptr addrspace(11) %directional.from.0, align 4
  %directional.to.0 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 %zero
  store float %directional.value.0, ptr %directional.to.0, align 4
  %directional.from.1 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 1)
  %directional.value.1 = load float, ptr addrspace(11) %directional.from.1, align 4
  %directional.to.1 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 1
  store float %directional.value.1, ptr %directional.to.1, align 4
  %directional.from.2 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 2)
  %directional.value.2 = load float, ptr addrspace(11) %directional.from.2, align 4
  %directional.to.2 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 2
  store float %directional.value.2, ptr %directional.to.2, align 4
  %directional.from.3 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 3)
  %directional.value.3 = load float, ptr addrspace(11) %directional.from.3, align 4
  %directional.to.3 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 3
  store float %directional.value.3, ptr %directional.to.3, align 4
  %directional.from.4 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 4)
  %directional.value.4 = load float, ptr addrspace(11) %directional.from.4, align 4
  %directional.to.4 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 4
  store float %directional.value.4, ptr %directional.to.4, align 4
  %directional.from.5 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 5)
  %directional.value.5 = load float, ptr addrspace(11) %directional.from.5, align 4
  %directional.to.5 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 5
  store float %directional.value.5, ptr %directional.to.5, align 4
  %directional.from.6 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 6)
  %directional.value.6 = load float, ptr addrspace(11) %directional.from.6, align 4
  %directional.to.6 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 6
  store float %directional.value.6, ptr %directional.to.6, align 4
  %directional.from.7 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 7)
  %directional.value.7 = load float, ptr addrspace(11) %directional.from.7, align 4
  %directional.to.7 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 7
  store float %directional.value.7, ptr %directional.to.7, align 4
  %directional.from.8 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 8)
  %directional.value.8 = load float, ptr addrspace(11) %directional.from.8, align 4
  %directional.to.8 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 8
  store float %directional.value.8, ptr %directional.to.8, align 4
  %directional.from.9 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 9)
  %directional.value.9 = load float, ptr addrspace(11) %directional.from.9, align 4
  %directional.to.9 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 9
  store float %directional.value.9, ptr %directional.to.9, align 4
  %directional.from.10 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 10)
  %directional.value.10 = load float, ptr addrspace(11) %directional.from.10, align 4
  %directional.to.10 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 10
  store float %directional.value.10, ptr %directional.to.10, align 4
  %directional.from.11 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 11)
  %directional.value.11 = load float, ptr addrspace(11) %directional.from.11, align 4
  %directional.to.11 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 11
  store float %directional.value.11, ptr %directional.to.11, align 4
  %directional.from.12 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 12)
  %directional.value.12 = load float, ptr addrspace(11) %directional.from.12, align 4
  %directional.to.12 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 12
  store float %directional.value.12, ptr %directional.to.12, align 4
  %directional.from.13 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 13)
  %directional.value.13 = load float, ptr addrspace(11) %directional.from.13, align 4
  %directional.to.13 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 13
  store float %directional.value.13, ptr %directional.to.13, align 4
  %directional.from.14 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 14)
  %directional.value.14 = load float, ptr addrspace(11) %directional.from.14, align 4
  %directional.to.14 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 14
  store float %directional.value.14, ptr %directional.to.14, align 4
  %directional.from.15 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %directional, i32 15)
  %directional.value.15 = load float, ptr addrspace(11) %directional.from.15, align 4
  %directional.to.15 = getelementptr inbounds [16 x float], ptr %directional.local, i32 0, i32 15
  store float %directional.value.15, ptr %directional.to.15, align 4
  %average.from.0 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %average, i32 0)
  %average.value.0 = load float, ptr addrspace(11) %average.from.0, align 4
  %average.to.0 = getelementptr inbounds [4 x float], ptr %average.local, i32 0, i32 %zero
  store float %average.value.0, ptr %average.to.0, align 4
  %average.from.1 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %average, i32 1)
  %average.value.1 = load float, ptr addrspace(11) %average.from.1, align 4
  %average.to.1 = getelementptr inbounds [4 x float], ptr %average.local, i32 0, i32 1
  store float %average.value.1, ptr %average.to.1, align 4
  %average.from.2 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %average, i32 2)
  %average.value.2 = load float, ptr addrspace(11) %average.from.2, align 4
  %average.to.2 = getelementptr inbounds [4 x float], ptr %average.local, i32 0, i32 2
  store float %average.value.2, ptr %average.to.2, align 4
  %average.from.3 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %average, i32 3)
  %average.value.3 = load float, ptr addrspace(11) %average.from.3, align 4
  %average.to.3 = getelementptr inbounds [4 x float], ptr %average.local, i32 0, i32 3
  store float %average.value.3, ptr %average.to.3, align 4
  %index.0 = add i32 %question, 0
  %from.0 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.0)
  %value.0 = load float, ptr addrspace(11) %from.0, align 4
  %index.1 = add i32 %question, 1
  %from.1 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.1)
  %value.1 = load float, ptr addrspace(11) %from.1, align 4
  %index.2 = add i32 %question, 2
  %from.2 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.2)
  %value.2 = load float, ptr addrspace(11) %from.2, align 4
  %index.3 = add i32 %question, 3
  %from.3 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.3)
  %value.3 = load float, ptr addrspace(11) %from.3, align 4
  %index.4 = add i32 %question, 4
  %from.4 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.4)
  %value.4 = load float, ptr addrspace(11) %from.4, align 4
  %index.5 = add i32 %question, 5
  %from.5 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.5)
  %value.5 = load float, ptr addrspace(11) %from.5, align 4
  %index.6 = add i32 %question, 6
  %from.6 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.6)
  %value.6 = load float, ptr addrspace(11) %from.6, align 4
  %index.7 = add i32 %question, 7
  %from.7 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.7)
  %value.7 = load float, ptr addrspace(11) %from.7, align 4
  %index.8 = add i32 %question, 8
  %from.8 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.8)
  %value.8 = load float, ptr addrspace(11) %from.8, align 4
  %index.9 = add i32 %question, 9
  %from.9 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.9)
  %value.9 = load float, ptr addrspace(11) %from.9, align 4
  %index.10 = add i32 %question, 10
  %from.10 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %questions, i32 %index.10)
  %value.10 = load float, ptr addrspace(11) %from.10, align 4
  call spir_func void @v3dTrialEvaluate(float %value.0, float %value.1, float %value.2, float %value.3, float %value.4, float %value.5, float %value.6, float %value.7, float %value.8, float %value.9, float %value.10, ptr %directional.local, ptr %average.local, ptr %answer)
  %answer.from.0 = getelementptr inbounds [4 x float], ptr %answer, i32 0, i32 0
  %answer.value.0 = load float, ptr %answer.from.0, align 4
  %answer.index.0 = add i32 %result, 0
  %answer.to.0 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %answers, i32 %answer.index.0)
  store float %answer.value.0, ptr addrspace(11) %answer.to.0, align 4
  %answer.from.1 = getelementptr inbounds [4 x float], ptr %answer, i32 0, i32 1
  %answer.value.1 = load float, ptr %answer.from.1, align 4
  %answer.index.1 = add i32 %result, 1
  %answer.to.1 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %answers, i32 %answer.index.1)
  store float %answer.value.1, ptr addrspace(11) %answer.to.1, align 4
  %answer.from.2 = getelementptr inbounds [4 x float], ptr %answer, i32 0, i32 2
  %answer.value.2 = load float, ptr %answer.from.2, align 4
  %answer.index.2 = add i32 %result, 2
  %answer.to.2 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %answers, i32 %answer.index.2)
  store float %answer.value.2, ptr addrspace(11) %answer.to.2, align 4
  %answer.from.3 = getelementptr inbounds [4 x float], ptr %answer, i32 0, i32 3
  %answer.value.3 = load float, ptr %answer.from.3, align 4
  %answer.index.3 = add i32 %result, 3
  %answer.to.3 = call ptr addrspace(11) @llvm.spv.resource.getpointer.p11.tspirv.VulkanBuffer_a0f32_12_1t(target("spirv.VulkanBuffer", [0 x float], 12, 1) %answers, i32 %answer.index.3)
  store float %answer.value.3, ptr addrspace(11) %answer.to.3, align 4
  ret void
}

attributes #0 = { convergent noinline norecurse "hlsl.numthreads"="64,1,1" "hlsl.shader"="compute" }
