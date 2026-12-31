/* Vulkan 1.1 output, the same picture as video_d3d12.c and built the same way, with the same shaders (made into SPIR-V by tools/spirv.py). Up to three
   frames are on their way at once; each has its own commands and its own memory for what goes to the graphics card, used again once the card is done
   with that frame. vulkan-1.dll comes with the graphics driver and is only looked for when the game starts. */
#define COBJMACROS
#include "cards_dxgi.h"
#include "hdart.h"
#define VK_NO_PROTOTYPES
#include "vulkan_core.h"
#include "vulkan_win32.h"
#include "spirv.h"
#define HD 3                                         /* HD picture is this many times the original */
#define SLOTS 3
#define BACKS 8
#define SETS 512                                     /* lists of pictures that the shaders of one frame can name */
#define GLOBAL_ X(CreateInstance) X(EnumerateInstanceExtensionProperties) X(EnumerateInstanceVersion) X(EnumerateInstanceLayerProperties)
#define INSTANCE_ X(CreateWin32SurfaceKHR) X(EnumeratePhysicalDevices) X(GetPhysicalDeviceProperties) X(GetPhysicalDeviceProperties2) X(GetPhysicalDeviceFeatures) X(GetPhysicalDeviceMemoryProperties) \
    X(GetPhysicalDeviceQueueFamilyProperties) X(GetPhysicalDeviceSurfaceSupportKHR) X(GetPhysicalDeviceSurfaceCapabilitiesKHR) X(GetPhysicalDeviceSurfaceFormatsKHR) X(GetPhysicalDeviceSurfacePresentModesKHR) \
    X(EnumerateDeviceExtensionProperties) X(CreateDevice) X(GetDeviceProcAddr)
#define DEVICE_ X(GetDeviceQueue) X(DeviceWaitIdle) X(CreateSwapchainKHR) X(DestroySwapchainKHR) X(GetSwapchainImagesKHR) X(AcquireNextImageKHR) X(QueuePresentKHR) X(QueueSubmit) X(CreateFence) X(WaitForFences) X(ResetFences) \
    X(CreateSemaphore) X(DestroySemaphore) X(CreateCommandPool) X(ResetCommandPool) X(AllocateCommandBuffers) X(BeginCommandBuffer) X(EndCommandBuffer) X(CreateBuffer) X(DestroyBuffer) X(GetBufferMemoryRequirements) \
    X(BindBufferMemory) X(CreateImage) X(DestroyImage) X(GetImageMemoryRequirements) X(BindImageMemory) X(AllocateMemory) X(FreeMemory) X(MapMemory) X(UnmapMemory) X(CreateImageView) X(DestroyImageView) X(CreateSampler) \
    X(CreateRenderPass) X(CreateFramebuffer) X(DestroyFramebuffer) X(CreateShaderModule) X(DestroyShaderModule) X(CreateDescriptorSetLayout) X(CreatePipelineLayout) X(CreateGraphicsPipelines) X(CreateDescriptorPool) \
    X(ResetDescriptorPool) X(AllocateDescriptorSets) X(UpdateDescriptorSets) X(CmdPipelineBarrier) X(CmdCopyBufferToImage) X(CmdCopyImageToBuffer) X(CmdCopyImage) X(CmdBeginRenderPass) X(CmdEndRenderPass) \
    X(CmdBindPipeline) X(CmdBindDescriptorSets) X(CmdPushConstants) X(CmdSetViewport) X(CmdSetScissor) X(CmdDraw)
#define X(n) static PFN_vk##n vk##n;
GLOBAL_ INSTANCE_ DEVICE_
#undef X
typedef struct { VkImage r; VkDeviceMemory m; VkImageView v; VkFramebuffer fb; VkFormat f; int state, w, h, n; } Tex;
typedef struct { VkBuffer r; VkDeviceMemory m; u8 *p; VkDeviceSize size, used; } Block;
typedef struct { VkCommandPool mem; VkCommandBuffer cmd; VkFence fence; VkSemaphore got; VkDescriptorPool sets; int busy; Block b[64]; int nb; Tex *trash; int ntrash, room; } Slot;
enum { NEW, COPY_TO, COPY_FROM, SHOWN, DRAWN, PRESENT };     /* what a picture is used for */
static const struct { VkImageLayout l; VkAccessFlags a; VkPipelineStageFlags s; } use[] = {
    {VK_IMAGE_LAYOUT_UNDEFINED, 0, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT}, {VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT}, {VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT},
    {VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT}, {VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT},
    {VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, 0, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT}};
static VkInstance I; static VkPhysicalDevice P; static VkDevice D; static VkQueue queue; static VkSurfaceKHR surface; static VkSwapchainKHR sc; static VkPhysicalDeviceMemoryProperties g_heap; static VkCommandBuffer L; static u32 g_family; static HWND win;
static Slot g_slot[SLOTS]; static int g_s, g_open, g_in, g_ready, g_remake, g_sync, g_width, g_nback, cw, ch, seen_w, seen_h; static char g_now[256] = "-"; static VkSurfaceFormatKHR g_format;
static VkRenderPass rp_rgba, rp_back; static VkSampler lin; static VkDescriptorSetLayout l_frame, l_art; static VkPipelineLayout sig_frame, sig_art; static VkPipeline p_pal, p_hd, p_out, p_back, p_art, p_film, p_over, p_mod;
static Tex t_back[BACKS], t_img, t_pal, t_src, t_hd; static VkSemaphore g_drawn[BACKS]; static VkBuffer g_inst, g_cell; static VkDeviceSize g_iat, g_cat, g_ilen, g_clen;
static Tex a_page[3], a_canvas, a_mask, a_fog, a_film[HD_FILMS + 1], a_lit; static int g_pages, g_failed, g_artw, g_full;
static int bad(const char *w, int r) { LOG("video: Vulkan: %s failed (%d)", w, r); return 0; }

/* ---- memory and order ---- */
static VkDeviceMemory memory(const VkMemoryRequirements *q, u32 want, u32 like) {      /* like: what would be better still */
    VkMemoryAllocateInfo a = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO}; VkDeviceMemory m; int i, pass, r = VK_ERROR_OUT_OF_DEVICE_MEMORY; a.allocationSize = q->size;
    for (pass = 0; pass < 2; pass++) for (i = 0; i < (int)g_heap.memoryTypeCount; i++) { u32 f = g_heap.memoryTypes[i].propertyFlags, w = pass ? want : want | like; if (!(q->memoryTypeBits >> i & 1) || (f & w) != w) continue; a.memoryTypeIndex = i; if (!(r = vkAllocateMemory(D, &a, NULL, &m))) return m; }
    bad("memory", r); return 0;
}
static int buffer(Block *b, VkDeviceSize size, int back) {      /* memory that both the game and the graphics card see; back: the card writes, the game reads */
    VkBufferCreateInfo d = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO}; VkMemoryRequirements q; int r; memset(b, 0, sizeof *b); d.size = b->size = size; d.usage = back ? VK_BUFFER_USAGE_TRANSFER_DST_BIT : VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    if ((r = vkCreateBuffer(D, &d, NULL, &b->r))) return bad("buffer", r); vkGetBufferMemoryRequirements(D, b->r, &q);
    if (!(b->m = memory(&q, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, back ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0)) || (r = vkBindBufferMemory(D, b->r, b->m, 0)) || (r = vkMapMemory(D, b->m, 0, VK_WHOLE_SIZE, 0, (void **)&b->p))) { vkDestroyBuffer(D, b->r, NULL); if (b->m) vkFreeMemory(D, b->m, NULL); memset(b, 0, sizeof *b); return bad("buffer memory", r); } return 1;
}
static void buffer_free(Block *b) { if (b->r) vkDestroyBuffer(D, b->r, NULL); if (b->m) vkFreeMemory(D, b->m, NULL); memset(b, 0, sizeof *b); }
static u8 *room(VkDeviceSize size, VkDeviceSize align, VkBuffer *r, VkDeviceSize *at) {      /* memory of this frame that the graphics card can read */
    Slot *s = &g_slot[g_s]; Block *b = s->nb ? &s->b[s->nb - 1] : NULL; VkDeviceSize o = b ? (b->used + align - 1) & ~(align - 1) : 0;
    if (!b || o + size > b->size) { if (s->nb == 64) return NULL; b = &s->b[s->nb]; if (!buffer(b, max(size, s->nb ? 32u << 20 : 8u << 20), 0)) return NULL; s->nb++; o = 0; }
    b->used = o + size; *r = b->r; *at = o; return b->p + o;
}
static void drop(Tex *t) { if (t->fb) vkDestroyFramebuffer(D, t->fb, NULL); if (t->v) vkDestroyImageView(D, t->v, NULL); if (t->r && t->m) vkDestroyImage(D, t->r, NULL); if (t->m) vkFreeMemory(D, t->m, NULL); memset(t, 0, sizeof *t); }
static void begin(void) {
    Slot *s = &g_slot[g_s]; VkCommandBufferBeginInfo b = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO}; if (g_open) return; if (s->busy) { vkWaitForFences(D, 1, &s->fence, VK_TRUE, UINT64_MAX); vkResetFences(D, 1, &s->fence); s->busy = 0; }
    while (s->nb > 1) buffer_free(&s->b[--s->nb]); if (s->nb) s->b[0].used = 0; while (s->ntrash) drop(&s->trash[--s->ntrash]);
    vkResetCommandPool(D, s->mem, 0); vkResetDescriptorPool(D, s->sets, 0); L = s->cmd; b.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT; vkBeginCommandBuffer(L, &b); g_open = 1; g_in = 0;
}
static void leave(void) { if (g_in) vkCmdEndRenderPass(L); g_in = 0; }      /* no more drawing into the current picture */
static int submit(VkSemaphore drawn) {                /* drawn: the picture goes into the window and has been waited for */
    static const VkPipelineStageFlags at = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT; Slot *s = &g_slot[g_s]; VkSubmitInfo i = {VK_STRUCTURE_TYPE_SUBMIT_INFO}; int r; leave(); vkEndCommandBuffer(L); g_open = 0; i.commandBufferCount = 1; i.pCommandBuffers = &L;
    if (drawn) { i.waitSemaphoreCount = i.signalSemaphoreCount = 1; i.pWaitSemaphores = &s->got; i.pWaitDstStageMask = &at; i.pSignalSemaphores = &drawn; } if ((r = vkQueueSubmit(queue, 1, &i, s->fence))) { static int said; if (!said++) bad("drawing", r); g_ready = 0; return 0; } s->busy = 1; g_s = (g_s + 1) % SLOTS; return 1;
}
static void bin(Tex *t) {                             /* let go of a picture once no frame needs it */
    Slot *s = &g_slot[g_s]; if (!t->r) return; if (s->ntrash == s->room) { Tex *n = realloc(s->trash, (s->room + 64) * sizeof *n); if (!n) return; s->trash = n; s->room += 64; } s->trash[s->ntrash++] = *t; memset(t, 0, sizeof *t);
}
static void state(Tex *t, int s) {
    VkImageMemoryBarrier b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER}; if (t->state == s && s != DRAWN) return; leave(); b.srcAccessMask = use[t->state].a; b.dstAccessMask = use[s].a; b.oldLayout = use[t->state].l; b.newLayout = use[s].l; b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = t->r; b.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; b.subresourceRange.levelCount = 1; b.subresourceRange.layerCount = t->n; vkCmdPipelineBarrier(L, use[t->state].s, use[s].s, 0, 0, NULL, 0, NULL, 1, &b); t->state = s;
}
static int view(Tex *t, int list, VkRenderPass rp) {
    VkImageViewCreateInfo v = {VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO}; VkFramebufferCreateInfo f = {VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO}; int r; v.image = t->r; v.viewType = list ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D; v.format = t->f; v.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; v.subresourceRange.levelCount = 1; v.subresourceRange.layerCount = t->n;
    if ((r = vkCreateImageView(D, &v, NULL, &t->v))) return bad("view", r); if (!rp) return 1; f.renderPass = rp; f.attachmentCount = 1; f.pAttachments = &t->v; f.width = t->w; f.height = t->h; f.layers = 1; if ((r = vkCreateFramebuffer(D, &f, NULL, &t->fb))) return bad("target", r); return 1;
}
static int texture(Tex *t, int w, int h, int n, VkFormat f, int list, int target) {
    VkImageCreateInfo d = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO}; VkMemoryRequirements q; int r; memset(t, 0, sizeof *t); d.imageType = VK_IMAGE_TYPE_2D; d.format = f; d.extent.width = w; d.extent.height = h; d.extent.depth = 1; d.mipLevels = 1; d.arrayLayers = n; d.samples = VK_SAMPLE_COUNT_1_BIT;
    d.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | (target ? VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT : 0); t->f = f; t->w = w; t->h = h; t->n = n; if ((r = vkCreateImage(D, &d, NULL, &t->r))) { t->r = 0; return bad("texture", r); }
    vkGetImageMemoryRequirements(D, t->r, &q); if (!(t->m = memory(&q, 0, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))) { vkDestroyImage(D, t->r, NULL); memset(t, 0, sizeof *t); return 0; } if ((r = vkBindImageMemory(D, t->r, t->m, 0)) || !view(t, list, target ? rp_rgba : 0)) { drop(t); return 0; } return 1;
}
static int target(Tex *t, int w, int h) { return texture(t, w, h, 1, VK_FORMAT_R8G8B8A8_UNORM, 0, 1); }
/* copy a picture into a texture; unit: bytes of one pixel, or of a block of 4 x 4 pixels */
static void put(Tex *t, int slice, int x, int y, int w, int h, int unit, int block, const u8 *px) {
    VkBufferImageCopy c = {0}; VkBuffer r; size_t size = (size_t)(w / block) * unit * (h / block); u8 *o = room(size, 16, &r, &c.bufferOffset); if (!o) return; memcpy(o, px, size); c.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; c.imageSubresource.baseArrayLayer = slice; c.imageSubresource.layerCount = 1;
    c.imageOffset.x = x; c.imageOffset.y = y; c.imageExtent.width = w; c.imageExtent.height = h; c.imageExtent.depth = 1; state(t, COPY_TO); leave(); vkCmdCopyBufferToImage(L, r, t->r, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
}
/* the pictures the shaders see: frame has them at 0 to 2, art at 2 to 9 behind its two lists; where there is none the palette stands in */
static void table(int art, Tex *const *v, int n) {
    VkDescriptorSetAllocateInfo a = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO}; VkDescriptorSet s; VkDescriptorImageInfo m[8]; VkDescriptorBufferInfo b[2] = {{g_inst, g_iat, g_ilen}, {g_cell, g_cat, g_clen}}; VkWriteDescriptorSet w[2] = {{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}, {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET}}; int i, r;
    a.descriptorPool = g_slot[g_s].sets; a.descriptorSetCount = 1; a.pSetLayouts = art ? &l_art : &l_frame; if ((r = vkAllocateDescriptorSets(D, &a, &s))) { static int said; if (!said++) bad("list of pictures", r); return; }
    for (i = 0; i < n; i++) { m[i].sampler = 0; m[i].imageView = v[i] && v[i]->r ? v[i]->v : t_pal.v; m[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL; }
    w[0].dstSet = w[1].dstSet = s; w[0].dstBinding = art ? 2 : 0; w[0].descriptorCount = n; w[0].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE; w[0].pImageInfo = m; w[1].dstBinding = 0; w[1].descriptorCount = 2; w[1].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; w[1].pBufferInfo = b;
    vkUpdateDescriptorSets(D, art ? 2 : 1, w, 0, NULL); vkCmdBindDescriptorSets(L, VK_PIPELINE_BIND_POINT_GRAPHICS, art ? sig_art : sig_frame, 0, 1, &s, 0, NULL);
}
static void show(Tex *t) { if (t->r) state(t, SHOWN); }
static void area(Tex *t, VkRenderPass rp, int x, int y, int w, int h) {      /* a black picture to draw into, and the part of it that is drawn */
    VkRenderPassBeginInfo b = {VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO}; VkClearValue c = {{{0, 0, 0, 1}}}; VkViewport v = {(float)x, (float)y, (float)w, (float)h, 0, 1}; VkRect2D r; int x1 = min(x + w, t->w), y1 = min(y + h, t->h); state(t, DRAWN); leave();
    b.renderPass = rp; b.framebuffer = t->fb; b.renderArea.extent.width = t->w; b.renderArea.extent.height = t->h; b.clearValueCount = 1; b.pClearValues = &c; vkCmdBeginRenderPass(L, &b, VK_SUBPASS_CONTENTS_INLINE); g_in = 1;
    x = max(x, 0); y = max(y, 0); r.offset.x = x; r.offset.y = y; r.extent.width = max(x1 - x, 0); r.extent.height = max(y1 - y, 0); vkCmdSetViewport(L, 0, 1, &v); vkCmdSetScissor(L, 0, 1, &r);
}
static void pipe_use(VkPipeline p) { vkCmdBindPipeline(L, VK_PIPELINE_BIND_POINT_GRAPHICS, p); }
static void constants(VkPipelineLayout l, const void *k) {     /* 32 bytes for the art, 48 for the frame */
    vkCmdPushConstants(L, l, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, l == sig_art ? 32 : 48, k); }

/* ---- start ---- */
static VkRenderPass render_pass(VkFormat f) {
    VkAttachmentDescription a = {0}; VkAttachmentReference c = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}; VkSubpassDescription s = {0}; VkRenderPassCreateInfo d = {VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO}; VkRenderPass p; int r; a.format = f; a.samples = VK_SAMPLE_COUNT_1_BIT; a.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; a.storeOp = VK_ATTACHMENT_STORE_OP_STORE; a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; a.initialLayout = a.finalLayout = c.layout;
    s.colorAttachmentCount = 1; s.pColorAttachments = &c; d.attachmentCount = 1; d.pAttachments = &a; d.subpassCount = 1; d.pSubpasses = &s; if ((r = vkCreateRenderPass(D, &d, NULL, &p))) { bad("render pass", r); return 0; } return p;
}
static VkPipelineLayout layout(int art, VkDescriptorSetLayout *set) {      /* frame: pictures 0-2; art: lists 0 and 1, pictures 2-9; both: smooth reading at 20, 32 bytes of constants */
    VkDescriptorSetLayoutBinding b[11] = {0}; VkDescriptorSetLayoutCreateInfo d = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO}; VkPushConstantRange k = {VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, art ? 32 : 48}; VkPipelineLayoutCreateInfo l = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO}; VkPipelineLayout o; int i, n = art ? 10 : 3, r;
    for (i = 0; i <= n; i++) { b[i].binding = i < n ? i : 20; b[i].descriptorCount = 1; b[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT; b[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE; if (art && i < 2) { b[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; b[i].stageFlags |= VK_SHADER_STAGE_VERTEX_BIT; } if (i == n) { b[i].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER; b[i].pImmutableSamplers = &lin; } }
    d.bindingCount = n + 1; d.pBindings = b; if ((r = vkCreateDescriptorSetLayout(D, &d, NULL, set))) { bad("layout", r); return 0; } l.setLayoutCount = 1; l.pSetLayouts = set; l.pushConstantRangeCount = 1; l.pPushConstantRanges = &k; if ((r = vkCreatePipelineLayout(D, &l, NULL, &o))) { bad("layout", r); return 0; } return o;
}
static VkShaderModule module(const uint32_t *code, size_t n) { VkShaderModuleCreateInfo d = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO}; VkShaderModule m; int r; d.codeSize = n; d.pCode = code; if ((r = vkCreateShaderModule(D, &d, NULL, &m))) { bad("shader", r); return 0; } return m; }
static VkPipeline pipe_(VkPipelineLayout sig, VkRenderPass rp, const uint32_t *vs, size_t nv, const char *vn, const uint32_t *ps, size_t np, const char *pn, int blend) {     /* blend: 0 none, 1 screen = c + screen * k, 2 on top */
    static const VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR}; VkPipeline p = 0; int r;
    VkPipelineShaderStageCreateInfo s[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}, {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO}}; VkPipelineVertexInputStateCreateInfo in = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO}; VkPipelineInputAssemblyStateCreateInfo ia = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    VkPipelineViewportStateCreateInfo v = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; VkPipelineRasterizationStateCreateInfo rs = {VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO}; VkPipelineMultisampleStateCreateInfo ms = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    VkPipelineColorBlendAttachmentState b = {0}; VkPipelineColorBlendStateCreateInfo cb = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO}; VkPipelineDynamicStateCreateInfo dy = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO}; VkGraphicsPipelineCreateInfo d = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    s[0].stage = VK_SHADER_STAGE_VERTEX_BIT; s[0].pName = vn; s[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; s[1].pName = pn; s[0].module = module(vs, nv); s[1].module = module(ps, np); ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; v.viewportCount = v.scissorCount = 1; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    b.blendEnable = blend != 0; b.colorWriteMask = 15; b.colorBlendOp = b.alphaBlendOp = VK_BLEND_OP_ADD; b.srcColorBlendFactor = b.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE; b.dstColorBlendFactor = blend == 1 ? VK_BLEND_FACTOR_SRC1_COLOR : blend ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ZERO; b.dstAlphaBlendFactor = blend == 1 ? VK_BLEND_FACTOR_SRC1_ALPHA : blend ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ZERO;
    cb.attachmentCount = 1; cb.pAttachments = &b; dy.dynamicStateCount = 2; dy.pDynamicStates = dyn; d.stageCount = 2; d.pStages = s; d.pVertexInputState = &in; d.pInputAssemblyState = &ia; d.pViewportState = &v; d.pRasterizationState = &rs; d.pMultisampleState = &ms; d.pColorBlendState = &cb; d.pDynamicState = &dy; d.layout = sig; d.renderPass = rp;
    if (s[0].module && s[1].module && (r = vkCreateGraphicsPipelines(D, 0, 1, &d, NULL, &p))) { bad(pn, r); p = 0; } if (s[0].module) vkDestroyShaderModule(D, s[0].module, NULL); if (s[1].module) vkDestroyShaderModule(D, s[1].module, NULL); return p;
}
#define PIPE(sig, rp, set, vs, ps, blend) pipe_(sig, rp, set##_##vs, sizeof set##_##vs, #vs, set##_##ps, sizeof set##_##ps, #ps, blend)
static void chain_free(void) { int i; for (i = 0; i < g_nback; i++) { t_back[i].m = 0; drop(&t_back[i]); if (g_drawn[i]) vkDestroySemaphore(D, g_drawn[i], NULL); g_drawn[i] = 0; } g_nback = 0; }
#define HDR_F VK_FORMAT_A2B10G10R10_UNORM_PACK32
static int g_hdr, g_hdrset; static VkRenderPass rp_hdr; static VkPipeline p_hdr;     /* the window shows HDR now; what was asked for then */
static int hdr_format(void) { VkSurfaceFormatKHR f[64]; u32 n = 64, i; if (!p_hdr || vkGetPhysicalDeviceSurfaceFormatsKHR(P, surface, &n, f) < 0) return 0; for (i = 0; i < n; i++) if (f[i].format == HDR_F && f[i].colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT) return 1; return 0; }
static int chain(void) {                              /* the pictures the window shows in turn; 0: none now, for example because the window is an icon */
    VkSwapchainCreateInfoKHR d = {VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR}; VkSemaphoreCreateInfo sd = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}; VkSurfaceCapabilitiesKHR c; VkPresentModeKHR m[16]; VkImage im[BACKS]; VkSwapchainKHR old = sc; RECT rc; u32 n = 16; int i, r; vkDeviceWaitIdle(D); chain_free(); g_remake = 1;
    GetClientRect(win, &rc); seen_w = rc.right; seen_h = rc.bottom; if ((r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(P, surface, &c))) return bad("window", r); if (c.currentExtent.width == ~0u) { c.currentExtent.width = min(max((u32)rc.right, c.minImageExtent.width), c.maxImageExtent.width); c.currentExtent.height = min(max((u32)rc.bottom, c.minImageExtent.height), c.maxImageExtent.height); }
    if (!c.currentExtent.width || !c.currentExtent.height) return 0; g_sync = vsync_on(); d.presentMode = VK_PRESENT_MODE_FIFO_KHR; if (!g_sync) { vkGetPhysicalDeviceSurfacePresentModesKHR(P, surface, &n, m); for (i = 0; i < (int)n; i++) if (m[i] == VK_PRESENT_MODE_IMMEDIATE_KHR && d.presentMode != VK_PRESENT_MODE_MAILBOX_KHR) d.presentMode = m[i]; else if (m[i] == VK_PRESENT_MODE_MAILBOX_KHR) d.presentMode = m[i]; }
    d.surface = surface; d.minImageCount = max(3, c.minImageCount); if (c.maxImageCount) d.minImageCount = min(d.minImageCount, c.maxImageCount); g_hdr = hdr_wanted() && hdr_format(); d.imageFormat = g_hdr ? HDR_F : g_format.format; d.imageColorSpace = g_hdr ? VK_COLOR_SPACE_HDR10_ST2084_EXT : g_format.colorSpace; g_hdrset = hdr_wanted(); if (g_hdrset) LOG("video: HDR %s", g_hdr ? "on" : "not offered for this window"); d.imageExtent = c.currentExtent; d.imageArrayLayers = 1; d.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; d.preTransform = c.currentTransform; d.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR; if (!(c.supportedCompositeAlpha & d.compositeAlpha)) d.compositeAlpha = VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR; d.clipped = VK_TRUE; d.oldSwapchain = old;
    r = vkCreateSwapchainKHR(D, &d, NULL, &sc); if (old) vkDestroySwapchainKHR(D, old, NULL); if (r) { sc = 0; return bad("swapchain", r); } n = BACKS; if ((r = vkGetSwapchainImagesKHR(D, sc, &n, im))) return bad("swapchain pictures", r); cw = d.imageExtent.width; ch = d.imageExtent.height;
    for (i = 0; i < (int)n; i++) { Tex *t = &t_back[i]; memset(t, 0, sizeof *t); t->r = im[i]; t->f = d.imageFormat; t->w = cw; t->h = ch; t->n = 1; g_nback = i + 1; if (!view(t, 0, g_hdr ? rp_hdr : rp_back) || vkCreateSemaphore(D, &sd, NULL, &g_drawn[i])) return 0; } g_remake = 0; return 1;
}
static int able(VkPhysicalDevice p, u32 *family) {     /* can this card draw the game in this window */
    VkPhysicalDeviceProperties q; VkPhysicalDeviceFeatures f; VkQueueFamilyProperties qf[16]; VkExtensionProperties *e; u32 n = 16, i, ok = 0; vkGetPhysicalDeviceProperties(p, &q); vkGetPhysicalDeviceFeatures(p, &f); if (q.apiVersion < VK_API_VERSION_1_1 || !f.dualSrcBlend || !f.textureCompressionBC) return 0;
    if (!vkEnumerateDeviceExtensionProperties(p, NULL, &i, NULL) && (e = malloc((i + 1) * sizeof *e))) { vkEnumerateDeviceExtensionProperties(p, NULL, &i, e); while (i--) if (!strcmp(e[i].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) ok = 1; free(e); } if (!ok) return 0;
    vkGetPhysicalDeviceQueueFamilyProperties(p, &n, qf); for (i = 0; i < n; i++) { VkBool32 s = 0; vkGetPhysicalDeviceSurfaceSupportKHR(p, i, surface, &s); if ((qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && s) { *family = i; return 1; } } return 0;
}
static int choose(void) {                             /* the card the player chose, by the order Direct3D knows them in, or the main one; else the first that can */
    VkPhysicalDevice p[16]; u32 n = 16, i, f; int k = g_set[S_DEVICE], best = -1; IDXGIAdapter *a = card_open(k && k <= cards() ? k - 1 : 0); DXGI_ADAPTER_DESC d; int known = a && SUCCEEDED(IDXGIAdapter_GetDesc(a, &d)); if (a) IDXGIAdapter_Release(a); if (vkEnumeratePhysicalDevices(I, &n, p) < 0) return 0;
    for (i = 0; i < n; i++) { VkPhysicalDeviceIDProperties id = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ID_PROPERTIES}; VkPhysicalDeviceProperties2 q = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2}; int v; if (!able(p[i], &f)) continue; q.pNext = &id; vkGetPhysicalDeviceProperties2(p[i], &q);
        v = q.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 : q.properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0; if (known && id.deviceLUIDValid && !memcmp(id.deviceLUID, &d.AdapterLuid, 8)) v = 3; if (v > best) { best = v; P = p[i]; g_family = f; strcpy(g_now, q.properties.deviceName); } } return best >= 0;
}
static VKAPI_ATTR VkBool32 VKAPI_CALL message(VkDebugUtilsMessageSeverityFlagBitsEXT s, VkDebugUtilsMessageTypeFlagsEXT t, const VkDebugUtilsMessengerCallbackDataEXT *m, void *u) { static LONG said; (void)s; (void)t; (void)u; if (InterlockedIncrement(&said) <= 40) LOG("video: Vulkan check: %.900s", m->pMessage); return VK_FALSE; }
static const char *start(void) {                     /* NULL, or why not */
    static const char *ext[4] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME}; static int hdr; static const char *const dext[] = {VK_KHR_SWAPCHAIN_EXTENSION_NAME}, *const check[] = {"VK_LAYER_KHRONOS_validation"}; static const float one = 1; PFN_vkGetInstanceProcAddr get; HMODULE m = LoadLibraryExA("vulkan-1.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32); int i, r;
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO}; VkInstanceCreateInfo ic = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; VkWin32SurfaceCreateInfoKHR s = {VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR}; VkDeviceQueueCreateInfo q = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO}; VkDeviceCreateInfo dc = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO}; VkPhysicalDeviceFeatures ft = {0}; u32 n = 0, v = 0; VkSurfaceFormatKHR f[64];
    VkSamplerCreateInfo sm = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; VkCommandPoolCreateInfo cp = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO}; VkFenceCreateInfo fc = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO}; VkSemaphoreCreateInfo se = {VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}; VkDescriptorPoolSize ps[3] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, SETS * 8}, {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, SETS * 2}, {VK_DESCRIPTOR_TYPE_SAMPLER, SETS}}; VkDescriptorPoolCreateInfo dp = {VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    if (!m || !(get = (PFN_vkGetInstanceProcAddr)(void *)GetProcAddress(m, "vkGetInstanceProcAddr"))) return "the graphics driver has no Vulkan";
#define X(n) vk##n = (PFN_vk##n)get(NULL, "vk" #n);
    GLOBAL_
#undef X
    if (!vkEnumerateInstanceVersion || vkEnumerateInstanceVersion(&v) || v < VK_API_VERSION_1_1) return "the graphics driver has only Vulkan 1.0, and 1.1 is needed";
    app.apiVersion = VK_API_VERSION_1_1; app.pApplicationName = "L.E.D. Wars"; ic.pApplicationInfo = &app; ic.enabledExtensionCount = 2; ic.ppEnabledExtensionNames = ext; { VkExtensionProperties *e; u32 c = 0, j; if (vkEnumerateInstanceExtensionProperties && !vkEnumerateInstanceExtensionProperties(NULL, &c, NULL) && c && (e = malloc(c * sizeof *e))) { vkEnumerateInstanceExtensionProperties(NULL, &c, e); for (j = 0; j < c; j++) if (!strcmp(e[j].extensionName, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME)) { ext[ic.enabledExtensionCount++] = VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME; hdr = 1; break; } free(e); } }
    if (g_test && getenv("LEDWARS_VK_DEBUG")) { ic.enabledLayerCount = 1; ic.ppEnabledLayerNames = check; ext[ic.enabledExtensionCount++] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME; }     /* test aid: Khronos' own checks, when they are installed */
    if ((r = vkCreateInstance(&ic, NULL, &I))) { bad("instance", r); return "Vulkan did not start"; }
#define X(n) if (!(vk##n = (PFN_vk##n)get(I, "vk" #n))) return "Vulkan has no " #n;
    INSTANCE_
#undef X
    if (ic.enabledLayerCount) { VkDebugUtilsMessengerCreateInfoEXT md = {VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT}; VkDebugUtilsMessengerEXT o; PFN_vkCreateDebugUtilsMessengerEXT make = (PFN_vkCreateDebugUtilsMessengerEXT)get(I, "vkCreateDebugUtilsMessengerEXT");
        md.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT; md.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT; md.pfnUserCallback = message; if (make && !make(I, &md, NULL, &o)) LOG("video: Vulkan checks are on"); }
    s.hinstance = GetModuleHandleA(NULL); s.hwnd = win; if ((r = vkCreateWin32SurfaceKHR(I, &s, NULL, &surface))) { bad("window", r); return "Vulkan cannot draw in this window"; } if (!choose()) return "no graphics card here has Vulkan 1.1 with all that the game needs"; vkGetPhysicalDeviceMemoryProperties(P, &g_heap);
    q.queueFamilyIndex = g_family; q.queueCount = 1; q.pQueuePriorities = &one; ft.dualSrcBlend = ft.textureCompressionBC = VK_TRUE; dc.queueCreateInfoCount = 1; dc.pQueueCreateInfos = &q; dc.enabledExtensionCount = 1; dc.ppEnabledExtensionNames = dext; dc.pEnabledFeatures = &ft; if ((r = vkCreateDevice(P, &dc, NULL, &D))) { bad("device", r); return "Vulkan did not start"; }
#define X(n) if (!(vk##n = (PFN_vk##n)vkGetDeviceProcAddr(D, "vk" #n))) return "Vulkan has no " #n;
    DEVICE_
#undef X
    vkGetDeviceQueue(D, g_family, 0, &queue); n = 64; if (vkGetPhysicalDeviceSurfaceFormatsKHR(P, surface, &n, f) < 0 || !n) return "Vulkan cannot draw in this window"; g_format = f[0]; for (i = n; i--;) if (f[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && f[i].format == VK_FORMAT_B8G8R8A8_UNORM) g_format = f[i]; for (i = n; i--;) if (f[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR && f[i].format == VK_FORMAT_R8G8B8A8_UNORM) g_format = f[i];
    sm.magFilter = sm.minFilter = VK_FILTER_LINEAR; sm.addressModeU = sm.addressModeV = sm.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; cp.queueFamilyIndex = g_family; dp.maxSets = SETS; dp.poolSizeCount = 3; dp.pPoolSizes = ps; if ((r = vkCreateSampler(D, &sm, NULL, &lin))) { bad("sampler", r); return "Vulkan did not start"; }
    for (i = 0; i < SLOTS; i++) { Slot *k = &g_slot[i]; VkCommandBufferAllocateInfo a = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO}; if (!(r = vkCreateCommandPool(D, &cp, NULL, &k->mem))) { a.commandPool = k->mem; a.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; a.commandBufferCount = 1; r = vkAllocateCommandBuffers(D, &a, &k->cmd); } if (r || (r = vkCreateFence(D, &fc, NULL, &k->fence)) || (r = vkCreateSemaphore(D, &se, NULL, &k->got)) || (r = vkCreateDescriptorPool(D, &dp, NULL, &k->sets))) { bad("commands", r); return "Vulkan did not start"; } }
    if (!(rp_rgba = render_pass(VK_FORMAT_R8G8B8A8_UNORM)) || !(rp_back = render_pass(g_format.format)) || !(sig_frame = layout(0, &l_frame)) || !(sig_art = layout(1, &l_art)) || !texture(&t_pal, 256, 1, 1, VK_FORMAT_R8G8B8A8_UNORM, 0, 0)) return "Vulkan did not start";
    if (!(p_pal = PIPE(sig_frame, rp_rgba, spv_frame, vs, ps_pal, 0)) || !(p_hd = PIPE(sig_frame, rp_rgba, spv_frame, vs, ps_hd, 0)) || !(p_out = PIPE(sig_frame, rp_rgba, spv_frame, vs, ps_out, 0)) || !(p_back = PIPE(sig_frame, rp_back, spv_frame, vs, ps_out, 0))) return "a shader failed, see ledwars.log"; if (hdr && (rp_hdr = render_pass(HDR_F))) p_hdr = PIPE(sig_frame, rp_hdr, spv_frame, vs, ps_out, 0); g_remake = 1; return NULL;
}
static int init(HWND w) {
    const char *why; win = w; if (!(why = start())) { g_ready = 1; LOG("video: Vulkan ready on %s", g_now); return 1; } bad(why, 0);
    if (!g_test) { char s[400]; sprintf(s, "This copy of the game draws with Vulkan, and that does not work on this PC: %s.\n\nUpdate the graphics driver, or open the launcher and build the game with Direct3D 11.", why); MessageBoxA(w, s, "L.E.D. Wars", MB_ICONERROR); } return 0;
}

/* ---- HD art ---- */
static int pages(int n) {                             /* colour, mask, and the 1x layer, all with the same places */
    static const VkFormat f[3] = {VK_FORMAT_BC3_UNORM_BLOCK, VK_FORMAT_BC5_UNORM_BLOCK, VK_FORMAT_R8G8B8A8_UNORM}; Tex t[3] = {0}; int i, k;
    for (i = 0; i < 3; i++) { int z = i == 2 ? HD_PAGE : HD_PAGE * HX; if (!texture(&t[i], z, z, n, f[i], 1, 0)) { for (k = 0; k < 3; k++) drop(&t[k]); LOG("hd art: no memory for %d pages", n); return 0; } }
    for (i = 0; i < 3; i++) { if (g_pages) { VkImageCopy c = {0}; c.srcSubresource.aspectMask = c.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; c.srcSubresource.layerCount = c.dstSubresource.layerCount = g_pages; c.extent.width = t[i].w; c.extent.height = t[i].h; c.extent.depth = 1; state(&a_page[i], COPY_FROM); state(&t[i], COPY_TO); vkCmdCopyImage(L, a_page[i].r, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, t[i].r, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c); state(&t[i], SHOWN); } bin(&a_page[i]); a_page[i] = t[i]; }
    g_pages = n; return 1;
}
static int load(int i) {
    HdImg *g = &hd_img[i]; HdEnt *e = &hd_ent[i]; int w = HD_BC(e->w), h = HD_BC(e->h); if (g->page >= 0) return 1; if (!hd_place(g, e->w, e->h, g_pages, pages)) { g->page = -1; return 0; }
    put(&a_page[0], g->page, g->x * HX, g->y * HX, w, h, 16, 4, hd_file + e->col); if (e->mask) put(&a_page[1], g->page, g->x * HX, g->y * HX, w, h, 16, 4, hd_file + e->mask); if (g->has) put(&a_page[2], g->page, g->x, g->y, e->w, e->h, 4, 1, g->aux); return 1;
}
static void film_load(int i) {
    HdFilm *f = &hd_film[i]; Tex *t = &a_film[i]; if (!f->used || (!f->upload && t->r)) return; if (t->r && (t->w != f->fw || t->h != f->fh)) bin(t); if (!t->r && !texture(t, f->fw, f->fh, 1, VK_FORMAT_R8G8B8A8_UNORM, 0, 0)) return; put(t, 0, 0, 0, f->fw, f->fh, 4, 1, f->rgba); f->upload = 0;
}
static int art_ready(void) {
    double t = now_ms(); if (g_failed) return 0;
    if (!p_art) { if (!(p_art = PIPE(sig_art, rp_rgba, spv, vs_art, ps_art, 1)) || !(p_film = PIPE(sig_art, rp_rgba, spv, vs_art, ps_film, 1)) || !(p_over = PIPE(sig_art, rp_rgba, spv, vs_cell, ps_over, 2)) || !(p_mod = PIPE(sig_art, rp_rgba, spv, vs_full, ps_modern, 0))) { g_failed = 1; return 0; } LOG("hd art: graphics ready in %.0f ms", now_ms() - t); }
    if (g_artw != g_w) { g_artw = 0; bin(&a_canvas); bin(&a_lit); bin(&a_mask); bin(&a_fog); if (!target(&a_canvas, g_w * HX, GH * HX) || !target(&a_lit, g_w * HX, GH * HX) || !texture(&a_mask, g_w, GH, 1, VK_FORMAT_R8_UINT, 0, 0) || !texture(&a_fog, g_w, GH, 1, VK_FORMAT_R8_UNORM, 0, 0)) { g_failed = 1; return 0; } g_artw = g_w; g_full = 1; } return 1;
}
static void base(int n) { struct { float w, h; u32 base, pad; float gain[4]; } k = {(float)g_w, GH, n, hd_n | HX << 24, {hd_gain[0], hd_gain[1], hd_gain[2], HD_LOOK}}; constants(sig_art, &k); }
static Tex *art(void) {
    Tex *v[8] = {&a_page[0], &a_page[1], &a_page[2], &t_pal, &t_src, &a_mask, NULL, &a_fog}; u8 *p; int i, a, n = 0; if (!art_ready() || !hd_load_all(load)) return NULL; if (!g_pages && !pages(1)) { g_failed = 1; return NULL; } for (i = 0; i <= HD_FILMS; i++) film_load(i);
    g_ilen = (VkDeviceSize)(hd_n + 1 + HD_LIGHTS) * sizeof(HdInst); if (!(p = room(g_ilen, 256, &g_inst, &g_iat))) return NULL; { static HdInst t[HD_MAXOP + 1 + HD_LIGHTS]; memcpy(p, t, hd_instances(t) * sizeof *t); } g_cell = g_inst; g_cat = g_iat; g_clen = g_ilen;
    if (hd_left || g_full) put(&a_mask, 0, 0, 0, g_w, GH, 1, 1, hd_mask); g_full = hd_left > 0; for (i = 0; i < hd_n && hd_op[i].mode != O_FOG; i++); if (i < hd_n || a_fog.state == NEW) put(&a_fog, 0, 0, 0, g_w, GH, 1, 1, hd_fog);
    if (hd_left || HD_LOOK < 0) { static u32 c[GWMAX * GH / HD_CELL / HD_CELL]; VkBuffer r; VkDeviceSize at; n = hd_cells(c); if (n && (p = room(n * 4, 256, &r, &at))) { memcpy(p, c, n * 4); g_cell = r; g_cat = at; g_clen = n * 4; } else n = 0; }
    for (i = 0; i < 3; i++) show(&a_page[i]); show(&t_pal); show(&t_src); show(&a_mask); show(&a_fog); for (i = 0; i <= HD_FILMS; i++) show(&a_film[i]);
    area(&a_canvas, rp_rgba, 0, 0, g_w * HX, GH * HX); table(1, v, 8);
    for (a = 0; a < hd_n; a = i) { int f = (hd_op[a].mode & 15) == O_FILM; for (i = a + 1; i < hd_n && !f && (hd_op[i].mode & 15) != O_FILM; i++); if (f) { if (!a_film[hd_op[a].img].r) continue; if (v[6] != &a_film[hd_op[a].img]) { v[6] = &a_film[hd_op[a].img]; table(1, v, 8); } } base(a); pipe_use(f ? p_film : p_art); vkCmdDraw(L, 6, i - a, 0, 0); }
    if (n) { base(0); pipe_use(p_over); vkCmdDraw(L, 6, n, 0, 0); } if (HD_LOOK <= 0 || !playing()) return &a_canvas;
    show(&a_canvas); v[6] = &a_canvas; area(&a_lit, rp_rgba, 0, 0, g_w * HX, GH * HX); table(1, v, 8); base(0); pipe_use(p_mod); vkCmdDraw(L, 3, 1, 0, 0); return &a_lit;
}

/* ---- the frame ---- */
static int sized(void) {                             /* everything that depends on the width of the picture */
    if (g_width == g_w) return 1; g_width = 0; bin(&t_img); bin(&t_src); bin(&t_hd); if (!texture(&t_img, g_w, GH, 1, VK_FORMAT_R8_UINT, 0, 0) || !target(&t_src, g_w, GH) || !target(&t_hd, g_w * HD, GH * HD)) return 0; g_width = g_w; return 1;
}
static void pass(Tex *to, VkRenderPass rp, VkPipeline ps, Tex *from, int x, int y, int w, int h, const float *k) {
    Tex *v[3] = {&t_img, &t_pal, from}; show(&t_img); show(&t_pal); if (from) show(from); area(to, rp, x, y, w, h); constants(sig_frame, k); table(0, v, 3); pipe_use(ps); vkCmdDraw(L, 3, 1, 0, 0);
}
static Tex *g_art;                                   /* the last picture in the window was HD art */
static Tex *picture(const u8 *px, const u32 *pal, int again, float *k) {     /* the finished frame in full colour, enlarged when HD is on */
    int f = g_set[S_FILTER]; float q[8] = {g_set[S_BRIGHTNESS] / 100.f, g_set[S_CONTRAST] / 100.f, g_set[S_COLOUR] / 100.f, g_set[S_SCANLINES] / 100.f * .7f, (float)f, (float)g_w, GH, (float)HX}; Tex *a; memcpy(k, q, sizeof q); frame_extra(k, 0);
    put(&t_img, 0, 0, 0, g_w, GH, 1, 1, px); put(&t_pal, 0, 0, 0, 256, 1, 4, 1, (const u8 *)pal); if (again && f == 4 && g_art) return g_art;
    pass(&t_src, rp_rgba, p_pal, NULL, 0, 0, g_w, GH, k); if (f == 4) { if (hd_compose(px, pal) && (a = art())) return a; k[4] = 3; }     /* HD art, or the filter where there is none */
    if (f < 3) return &t_src; pass(&t_hd, rp_rgba, p_hd, &t_src, 0, 0, g_w * HD, GH * HD, k); return &t_hd;
}
static void draw(const u8 *px, const u32 *pal) {
    float k[12]; int x0 = 0, y0 = 0, x1 = g_w, y1 = GH, r = VK_NOT_READY, tries; u32 b = 0; RECT c; Tex *p; VkPresentInfoKHR i = {VK_STRUCTURE_TYPE_PRESENT_INFO_KHR}; static int lost; if (!g_ready) return; begin(); if (!sized()) return; p = picture(px, pal, 0, k); g_art = p == &a_canvas || p == &a_lit ? p : NULL;
    GetClientRect(win, &c); if (c.right != seen_w || c.bottom != seen_h || g_sync != vsync_on() || g_hdrset != hdr_wanted()) g_remake = 1;
    for (tries = 0; tries < 2; tries++) { if (g_remake && !chain()) { r = VK_NOT_READY; break; } r = vkAcquireNextImageKHR(D, sc, 1000000000, g_slot[g_s].got, 0, &b); if (r != VK_ERROR_OUT_OF_DATE_KHR) break; g_remake = 1; }
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { submit(0); frame_wait(); frame_shown(); if (r < 0 && r != VK_ERROR_OUT_OF_DATE_KHR && !lost) { lost = 1; bad("the next picture", r); } return; }     /* nothing to show it in: the window is an icon, or changes its size right now */
    to_client(&x0, &y0); to_client(&x1, &y1); t_back[b].state = NEW; frame_extra(k, p == &a_lit); if (!g_hdr) k[9] = 0; pass(&t_back[b], g_hdr ? rp_hdr : rp_back, g_hdr ? p_hdr : p_back, p, x0, y0, x1 - x0, y1 - y0, k); state(&t_back[b], PRESENT); if (!submit(g_drawn[b])) return;
    frame_wait(); i.waitSemaphoreCount = 1; i.pWaitSemaphores = &g_drawn[b]; i.swapchainCount = 1; i.pSwapchains = &sc; i.pImageIndices = &b; r = vkQueuePresentKHR(queue, &i); frame_shown(); if (r == VK_ERROR_OUT_OF_DATE_KHR) g_remake = 1; else if (r < 0 && !lost) { lost = 1; bad("showing the picture", r); }
}
static void shot(const char *path, const u8 *px, const u32 *pal, int w, int h) {
    float k[12]; Tex x, *p; Block b; VkBufferImageCopy c = {0}; VkMemoryBarrier m = {VK_STRUCTURE_TYPE_MEMORY_BARRIER}; if (!g_ready) return; begin(); if (!sized()) return; p = picture(px, pal, 1, k); if (!target(&x, w, h)) return; if (!buffer(&b, (VkDeviceSize)w * h * 4, 1)) { bin(&x); return; } frame_extra(k, p == &a_lit); pass(&x, rp_rgba, p_out, p, 0, 0, w, h, k); state(&x, COPY_FROM);
    c.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; c.imageSubresource.layerCount = 1; c.imageExtent.width = w; c.imageExtent.height = h; c.imageExtent.depth = 1; vkCmdCopyImageToBuffer(L, x.r, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b.r, 1, &c); m.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; m.dstAccessMask = VK_ACCESS_HOST_READ_BIT; vkCmdPipelineBarrier(L, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &m, 0, NULL, 0, NULL);
    if (submit(0)) { vkDeviceWaitIdle(D); shot_write(path, b.p, w * 4, w, h); } buffer_free(&b); drop(&x);
    if (g_set[S_FILTER] == 4) LOG("hd art: %s: %d calls, %.1f%% of the picture from the pack, %.2f ms processor, %d pages", path, hd_n, hd_n ? 100 - 100. * hd_left / (g_w * GH) : 0, hd_cpu, g_pages);
}
static const char *current(void) { return g_now; }
const Video video_vulkan = {"vulkan", init, draw, shot, cards, card, current};
