# labwc aborts when a client's dmabuf import fails after a smaller buffer (wlroots 0.20.2; fixed upstream in 0.20.3)

## Summary

A Wayland client can abort labwc by showing a small buffer and then attaching a larger dmabuf that the renderer cannot
import. wlroots keeps the old, small texture but uses the size of the new buffer as the source box, and the assertion in
`wlr_render_pass_add_texture()` fails.

wlroots has already fixed this: commit
[`e8c983808d8b98a71f991c16c24367494386958b`](https://gitlab.freedesktop.org/wlroots/wlroots/-/commit/e8c983808d8b98a71f991c16c24367494386958b)
("compositor: reset wlr_surface.buffer when texture creation fails", closes
[wlroots #4079](https://gitlab.freedesktop.org/wlroots/wlroots/-/work_items/4079)), backported to the 0.20 branch as
`9873a891f79bbdfe983a1e1dd2b4fdb44480b2ec` and released in 0.20.3. **Request for Orchard: update `wlroots0.20` to 0.20.3
or backport this commit.**

## Affected versions

| Version | State | Basis |
|---|---|---|
| Orchard `wlroots0.20 1:0.20.2-11`, `labwc 1:0.20.2-34`, `mesa-dev 1:27.0.0.16.233817.gb6c7ebdb156-1` | aborts | observed |
| wlroots 0.17.4, 0.18.0, 0.18.3, 0.19.0, 0.19.3, 0.20.0 - 0.20.2 | same early return and same assertion | source only, not run |
| wlroots 0.20.3 | contains the fix | source only, not run |

Hardware: Apple A12 (G11P), arm64, 16 KiB pages. The log shows EGL and the GLES2 renderer in use. Nothing in the cause
found below is specific to this GPU.

## Impact

The compositor process aborts (SIGABRT), which ends the graphical session: in our case the desktop shell went down and
was started again with a new labwc. No privileges are needed beyond access to the Wayland socket, and an ordinary
mistake in a client is enough. We hit it by playing a video in an Android app under Waydroid, whose hardware composer
sent decoded frames with a fourcc that Mesa does not know.

## Steps to reproduce

Run this against a nested or headless labwc, not your own session: it ends the compositor.

1. Create an `xdg_toplevel` and wait for the first configure.
2. Create a 64x64 linear `R8` dmabuf buffer, attach it, set a `wp_viewport` destination (for example 414x233), commit,
   and let it be shown.
3. Describe a 1280x720 frame with an unknown fourcc and one plane:
   - `zwp_linux_dmabuf_v1.create_params`
   - `zwp_linux_buffer_params_v1.add(fd, plane 0, offset 0, stride 1280, modifier 0)`
   - `zwp_linux_buffer_params_v1.create_immed(1280, 720, format 926497081, flags 0)`; the format is fourcc `9997`
     (Android's YVU420), which Mesa rejects
4. `wl_surface.attach` and `damage`, `wp_viewport.set_source(0, 0, 1280, 720)`, `wl_surface.commit`.

The dmabuf must be a valid one, large enough for the first plane. According to the source, step 4 should not need the
viewport source: without it, wlroots uses the full size of the new buffer. We only tested with it.

## Expected result

The client is disconnected, or its surface is not drawn. Other clients and the compositor keep running.

## Actual result

Compositor log (observed):

```
[ERROR] [EGL] command: eglCreateImageKHR, error: EGL_BAD_MATCH (0x3009), message: "unknown drm fourcc format"
[ERROR] [render/egl.c:818] eglCreateImageKHR failed
[ERROR] [types/buffer/client.c:109] Failed to create texture
[ERROR] [types/wlr_compositor.c:437] Failed to upload buffer
labwc: render/pass.c:23: wlr_render_pass_add_texture: Assertion `box->x >= 0 && box->y >= 0 && (uint32_t)(box->x + box->width) <= options->texture->width && (uint32_t)(box->y + box->height) <= options->texture->height' failed.
```

Backtrace from the core dump of the first crash (labwc frames were not symbolised):

```
raise
abort
__assert_fail
wlr_render_pass_add_texture   (libwlroots-0.20.so)
wlr_scene_output_build_state  (libwlroots-0.20.so)
n/a                           (labwc)
```

It was seen three ways: in the user's session, on a separate test labwc with the same Android video, and on the test
labwc with the small client described above.

## Root cause

From reading unmodified wlroots 0.20.2 (`d783533489e1f75d6886c2ab5c5960090ef268f8`). None of
Orchard's 10 patches in `packages/wlroots0.20/patches` (at `9b3d33f`) changes `types/wlr_compositor.c`, where the bug is.

1. `types/wlr_linux_dmabuf_v1.c:208`, `check_import_dmabuf()`: only checks that the kernel accepts each file descriptor.
   The format and the number of planes are not checked (`TODO: check number of planes`, line 215), so the buffer is
   accepted.
2. On commit, the surface takes the new buffer's size, and the viewport check (`types/wlr_viewporter.c:161`) passes
   because the source box does fit the new buffer.
3. `types/wlr_compositor.c:437`, `surface_apply_damage()`: the texture cannot be created. The function logs "Failed to
   upload buffer" and returns early, so `surface->buffer` still points to the previous 64x64 buffer.
4. `types/scene/surface.c:244` and `:313`, `surface_reconfigure()`: the source box comes from the new state (1280x720).
   At `:324` and `:351`, `surface->buffer` is not NULL, so the old buffer is set on the same scene node.
5. `types/scene/wlr_scene.c:1541` draws the 64x64 texture with a 1280x720 source box, and the assertion at
   `render/pass.c:23` aborts.

The upstream commit message describes the same mismatch between the old buffer and the new viewport.

## Suggested fix (not tested by us)

Preferred: update to wlroots 0.20.3, or backport the upstream commit. Its whole change is:

```diff
--- a/types/wlr_compositor.c
+++ b/types/wlr_compositor.c
@@ -435,7 +435,7 @@ static void surface_apply_damage(struct wlr_surface *surface) {
 
 	if (buffer == NULL) {
 		wlr_log(WLR_ERROR, "Failed to upload buffer");
-		return;
+		// Reset surface's client buffer to NULL to indicate failed upload
 	}
 
 	if (surface->buffer != NULL) {
```

With it, `surface->buffer` becomes NULL and `surface_reconfigure()` clears the scene buffer, so the surface should simply
not be drawn. Orchard's 10 wlroots patches apply
cleanly to 0.20.3, and the fix applies cleanly on top of 0.20.2 with those patches. We have not built either, checked
Orchard's labwc patches, or rerun the reproducer.

Reported to Orchard as [packages #158](https://github.com/OrchardLinux/packages/issues/158).

## Workaround used here

A library preloaded into the Android hardware composer corrects buffers before they are sent: it describes `9997` frames
as `YV12` with three planes, adds the missing second plane to `NV12`, and replaces formats the compositor did not
announce with `R8`. With it, the same reproducer and real video play without an abort. This protects only that one
client; any other client can still trigger the abort.
