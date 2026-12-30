/*
 * Lesson 12 (Custom Project): Multi-Source Detection + NvDCF Tracking + Per-Camera HUD
 * ------------------------------------------------------------------------------------
 * Simple Gujarati summary:
 *   4 alag-alag video sources (web thi download karela real MP4 clips) ne 1 j GPU batch ma
 *   ek sathe detect + track kare 6!
 *     - `uridecodebin` (x4)     -> alag-alag resolution/FPS wala MP4 automatic khole 6
 *     - `nvstreammux` (b=4)     -> 4 streams ne 1280x720 padding sathe 1 batch ma muke 6
 *     - `nvinfer` (b=4, FP16)   -> car / bicycle / person / road_sign detect kare 6
 *     - `nvtracker` (NvDCF)     -> darek camera ma UNIQUE tracking ID aape 6
 *     - Probe (`nvdsosd` sink)  -> darek camera na UNIQUE IDs count kare 6 + HUD + JSONL
 *     - `nvdsosd`               -> darek stream par boxes + ID + `CAM_0X` HUD draw kare 6
 *     - `nvmultistreamtiler`    -> 4 annotated cameras ne 1 crisp 2x2 grid (1280x720) ma jode 6!
 *     - `nvv4l2h264enc -> qtmux -> filesink` -> `out_multisource_grid.mp4` save kare 6
 */

#include <gst/gst.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gstnvdsmeta.h"

#define MAX_SOURCES          4
#define MUXER_WIDTH          1280
#define MUXER_HEIGHT         720
#define MUXER_BATCH_TIMEOUT  40000   // 40 ms
#define TILER_WIDTH          1280
#define TILER_HEIGHT         720
#define MAX_HUD_TEXT_LEN     160

#define CLASS_VEHICLE        0
#define CLASS_TWOWHEELER     1
#define CLASS_PERSON         2
#define CLASS_ROADSIGN       3

#define TRACKER_LL_LIB "/opt/nvidia/deepstream/deepstream/lib/libnvds_nvmultiobjecttracker.so"
#define TRACKER_LL_CFG "/opt/nvidia/deepstream/deepstream/samples/configs/deepstream-app/config_tracker_NvDCF_perf.yml"

typedef struct {
    guint        num_sources;
    guint64      frames[MAX_SOURCES];
    guint64      detections[MAX_SOURCES];
    guint        last_cars[MAX_SOURCES];
    guint        last_persons[MAX_SOURCES];
    guint        last_bikes[MAX_SOURCES];
    guint        last_frame_num[MAX_SOURCES];
    GHashTable  *unique_ids[MAX_SOURCES];   // Per-camera unique track_id set (O(1) insert/lookup!)
    FILE        *jsonl_fp;
} AppContext;

static void
write_json_escaped(FILE *fp, const char *s)
{
    fputc('"', fp);
    if (s) {
        for (const char *p = s; *p; p++) {
            if (*p == '"' || *p == '\\') fputc('\\', fp);
            if ((unsigned char)*p >= 0x20) fputc(*p, fp);
        }
    }
    fputc('"', fp);
}

// `uridecodebin` dynamic pad callback — connects only NVMM video stream
static void
cb_newpad(GstElement *decodebin, GstPad *pad, gpointer user_data)
{
    (void)decodebin;
    GstElement *src_bin = (GstElement *)user_data;
    GstCaps *caps = gst_pad_get_current_caps(pad);
    if (!caps) caps = gst_pad_query_caps(pad, NULL);
    if (!caps) return;

    const GstStructure *str = gst_caps_get_structure(caps, 0);
    const gchar *name = gst_structure_get_name(str);
    if (name && g_str_has_prefix(name, "video")) {
        GstCapsFeatures *feat = gst_caps_get_features(caps, 0);
        if (feat && gst_caps_features_contains(feat, "memory:NVMM")) {
            GstPad *ghost = gst_element_get_static_pad(src_bin, "src");
            if (ghost) {
                if (!gst_ghost_pad_set_target(GST_GHOST_PAD(ghost), pad)) {
                    g_printerr("[WARN] Ghost pad link failed.\n");
                }
                gst_object_unref(ghost);
            }
        }
    }
    gst_caps_unref(caps);
}

static GstElement *
create_source_bin(guint idx, const gchar *uri)
{
    gchar name[32];
    snprintf(name, sizeof(name), "cam-bin-%02u", idx);
    GstElement *bin = gst_bin_new(name);
    GstElement *dec = gst_element_factory_make("uridecodebin", "uri-decode-bin");
    if (!bin || !dec) return NULL;
    g_object_set(G_OBJECT(dec), "uri", uri, NULL);
    gst_element_add_pad(bin, gst_ghost_pad_new_no_target("src", GST_PAD_SRC));
    g_signal_connect(G_OBJECT(dec), "pad-added", G_CALLBACK(cb_newpad), bin);
    gst_bin_add(GST_BIN(bin), dec);
    return bin;
}

/*
 * tiler_sink_pad_buffer_probe
 * ---------------------------
 * Runs BEFORE `nvmultistreamtiler` merges all 4 streams into 1 grid frame.
 * Collects per-camera active counts, unique tracked IDs, color-codes boxes, and writes JSONL!
 */
static GstPadProbeReturn
tiler_sink_pad_buffer_probe(GstPad *pad, GstPadProbeInfo *info, gpointer u_data)
{
    (void)pad;
    AppContext *ctx = (AppContext *)u_data;
    GstBuffer *buf = GST_PAD_PROBE_INFO_BUFFER(info);
    if (!buf) return GST_PAD_PROBE_OK;

    NvDsBatchMeta *batch_meta = gst_buffer_get_nvds_batch_meta(buf);
    if (!batch_meta) return GST_PAD_PROBE_OK;

    for (NvDsMetaList *l_frame = batch_meta->frame_meta_list;
         l_frame != NULL; l_frame = l_frame->next)
    {
        NvDsFrameMeta *frame_meta = (NvDsFrameMeta *)(l_frame->data);
        guint sid = frame_meta->source_id;
        if (sid >= MAX_SOURCES) continue;

        guint cars = 0, bikes = 0, persons = 0, signs = 0, n_objs = 0;

        if (ctx->jsonl_fp) {
            fprintf(ctx->jsonl_fp,
                    "{\"cam\":\"CAM_%02u\",\"source_id\":%u,\"frame\":%u,\"objects\":[",
                    sid + 1, sid, frame_meta->frame_num);
        }

        for (NvDsMetaList *l_obj = frame_meta->obj_meta_list;
             l_obj != NULL; l_obj = l_obj->next)
        {
            NvDsObjectMeta *obj = (NvDsObjectMeta *)(l_obj->data);

            // Track unique ID per camera (store uint64 pointer-safe key via GUINT_TO_POINTER for IDs)
            g_hash_table_add(ctx->unique_ids[sid], GSIZE_TO_POINTER((gsize)obj->object_id));

            switch (obj->class_id) {
                case CLASS_VEHICLE:    cars++;    break;
                case CLASS_TWOWHEELER: bikes++;   break;
                case CLASS_PERSON:     persons++; break;
                case CLASS_ROADSIGN:   signs++;   break;
                default: break;
            }

            // Color-code bounding boxes by class (cars=cyan, persons=lime, bikes=amber)
            if (obj->class_id == CLASS_PERSON) {
                obj->rect_params.border_color = (NvOSD_ColorParams){0.1, 1.0, 0.2, 1.0};
            } else if (obj->class_id == CLASS_VEHICLE) {
                obj->rect_params.border_color = (NvOSD_ColorParams){0.0, 0.85, 1.0, 1.0};
            } else if (obj->class_id == CLASS_TWOWHEELER) {
                obj->rect_params.border_color = (NvOSD_ColorParams){1.0, 0.75, 0.0, 1.0};
            }
            obj->rect_params.border_width = 3;

            if (ctx->jsonl_fp) {
                if (n_objs > 0) fputc(',', ctx->jsonl_fp);
                const char *lbl = (obj->obj_label[0] != '\0') ? obj->obj_label : "unknown";
                fprintf(ctx->jsonl_fp,
                        "{\"track_id\":%lu,\"class_id\":%d,\"label\":",
                        (unsigned long)obj->object_id, obj->class_id);
                write_json_escaped(ctx->jsonl_fp, lbl);
                fprintf(ctx->jsonl_fp,
                        ",\"conf\":%.4f,\"bbox\":[%.1f,%.1f,%.1f,%.1f]}",
                        obj->confidence,
                        obj->rect_params.left, obj->rect_params.top,
                        obj->rect_params.left + obj->rect_params.width,
                        obj->rect_params.top  + obj->rect_params.height);
            }
            n_objs++;
        }

        guint unique_cnt = g_hash_table_size(ctx->unique_ids[sid]);
        if (ctx->jsonl_fp) {
            fprintf(ctx->jsonl_fp,
                    "],\"active\":{\"car\":%u,\"person\":%u,\"bike\":%u,\"sign\":%u},\"unique_total\":%u}\n",
                    cars, persons, bikes, signs, unique_cnt);
        }

        ctx->last_cars[sid]      = cars;
        ctx->last_persons[sid]   = persons;
        ctx->last_bikes[sid]     = bikes;
        ctx->last_frame_num[sid] = frame_meta->frame_num;
        ctx->frames[sid]++;
        ctx->detections[sid] += n_objs;

        if (frame_meta->frame_num % 100 == 0) {
            g_print("[CAM_%02u] Frame %4u | active=%2u (C=%u P=%u B=%u) | unique_ids=%u\n",
                    sid + 1, frame_meta->frame_num, n_objs, cars, persons, bikes, unique_cnt);
        }
    }
    return GST_PAD_PROBE_OK;
}

/*
 * osd_grid_probe
 * --------------
 * Runs AFTER `nvmultistreamtiler` (single 1280x720 composite frame!) and BEFORE `nvdsosd`.
 * Draws a crisp live HUD banner in each of the 4 grid tile corners so ALL 4 cameras display
 * their own counts & unique tracking IDs reliably (fixes batched-OSD stream-0-only limitation!).
 */
static GstPadProbeReturn
osd_grid_probe(GstPad *pad, GstPadProbeInfo *info, gpointer u_data)
{
    (void)pad;
    AppContext *ctx = (AppContext *)u_data;
    GstBuffer *buf = GST_PAD_PROBE_INFO_BUFFER(info);
    if (!buf) return GST_PAD_PROBE_OK;

    NvDsBatchMeta *batch_meta = gst_buffer_get_nvds_batch_meta(buf);
    if (!batch_meta || !batch_meta->frame_meta_list) return GST_PAD_PROBE_OK;

    NvDsFrameMeta *frame_meta = (NvDsFrameMeta *)(batch_meta->frame_meta_list->data);
    NvDsDisplayMeta *disp = nvds_acquire_display_meta_from_pool(batch_meta);
    guint rows = (ctx->num_sources <= 2) ? 1 : 2;
    guint cols = (ctx->num_sources == 1) ? 1 : 2;
    guint tile_w = TILER_WIDTH / cols;
    guint tile_h = TILER_HEIGHT / rows;

    disp->num_labels = ctx->num_sources;
    for (guint i = 0; i < ctx->num_sources; i++) {
        NvOSD_TextParams *txt = &disp->text_params[i];
        txt->display_text = g_malloc0(MAX_HUD_TEXT_LEN);
        snprintf(txt->display_text, MAX_HUD_TEXT_LEN,
                 "CAM_%02u | F=%u | C:%u P:%u B:%u | Uniq:%u",
                 i + 1, ctx->last_frame_num[i],
                 ctx->last_cars[i], ctx->last_persons[i], ctx->last_bikes[i],
                 g_hash_table_size(ctx->unique_ids[i]));
        txt->x_offset = (i % cols) * tile_w + 10;
        txt->y_offset = (i / cols) * tile_h + 10;
        txt->font_params.font_name = "Serif";
        txt->font_params.font_size = 13;
        txt->font_params.font_color = (NvOSD_ColorParams){1.0, 1.0, 1.0, 1.0};
        txt->set_bg_clr = 1;
        txt->text_bg_clr = (NvOSD_ColorParams){0.05, 0.05, 0.12, 0.85};
    }
    nvds_add_display_meta_to_frame(frame_meta, disp);
    return GST_PAD_PROBE_OK;
}

static gboolean
bus_call(GstBus *bus, GstMessage *msg, gpointer data)
{
    (void)bus;
    GMainLoop *loop = (GMainLoop *)data;
    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_EOS:
            g_print("[BUS] All cameras reached EOS — grid MP4 finalized.\n");
            g_main_loop_quit(loop);
            break;
        case GST_MESSAGE_ERROR: {
            gchar *debug = NULL;
            GError *err = NULL;
            gst_message_parse_error(msg, &err, &debug);
            g_printerr("[BUS ERROR] %s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
            if (debug) g_printerr("  Details: %s\n", debug);
            g_free(debug);
            g_error_free(err);
            g_main_loop_quit(loop);
            break;
        }
        default: break;
    }
    return TRUE;
}

int
main(int argc, char *argv[])
{
    if (argc < 5) {
        g_printerr("Usage: %s <pgie.txt> <out.mp4> <out.jsonl> <uri1> [uri2 ... uri4]\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *pgie_cfg  = argv[1];
    const char *out_mp4   = argv[2];
    const char *out_jsonl = argv[3];
    guint n_src = (guint)(argc - 4);
    if (n_src > MAX_SOURCES) n_src = MAX_SOURCES;

    AppContext ctx = {0};
    ctx.num_sources = n_src;
    for (guint i = 0; i < MAX_SOURCES; i++) {
        ctx.unique_ids[i] = g_hash_table_new(g_direct_hash, g_direct_equal);
    }
    ctx.jsonl_fp = fopen(out_jsonl, "w");
    if (!ctx.jsonl_fp) { perror("open jsonl"); return EXIT_FAILURE; }

    gst_init(&argc, &argv);
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);

    GstElement *pipeline   = gst_pipeline_new("lesson12-multisource-tracker");
    GstElement *streammux  = gst_element_factory_make("nvstreammux",        "stream-muxer");
    GstElement *pgie       = gst_element_factory_make("nvinfer",            "primary-detector");
    GstElement *tracker    = gst_element_factory_make("nvtracker",          "object-tracker");
    GstElement *conv1      = gst_element_factory_make("nvvideoconvert",     "conv-pre-osd");
    GstElement *nvosd      = gst_element_factory_make("nvdsosd",            "nv-osd");
    GstElement *tiler      = gst_element_factory_make("nvmultistreamtiler", "grid-tiler");
    GstElement *conv2      = gst_element_factory_make("nvvideoconvert",     "conv-pre-enc");
    GstElement *enc_caps   = gst_element_factory_make("capsfilter",         "enc-nv12-caps");
    GstElement *encoder    = gst_element_factory_make("nvv4l2h264enc",      "nv-h264-enc");
    GstElement *parser_out = gst_element_factory_make("h264parse",          "h264-parser-out");
    GstElement *muxer      = gst_element_factory_make("qtmux",              "mp4-muxer");
    GstElement *sink       = gst_element_factory_make("filesink",           "file-sink");

    if (!pipeline || !streammux || !pgie || !tracker || !conv1 || !nvosd || !tiler ||
        !conv2 || !enc_caps || !encoder || !parser_out || !muxer || !sink)
    {
        g_printerr("[FATAL] Element creation failed.\n");
        return EXIT_FAILURE;
    }

    gst_bin_add(GST_BIN(pipeline), streammux);
    for (guint i = 0; i < n_src; i++) {
        GstElement *src_bin = create_source_bin(i, argv[4 + i]);
        if (!src_bin) { g_printerr("[FATAL] create_source_bin(%u) failed\n", i); return EXIT_FAILURE; }
        gst_bin_add(GST_BIN(pipeline), src_bin);
        gchar pad_name[16];
        snprintf(pad_name, sizeof(pad_name), "sink_%u", i);
        GstPad *sinkpad = gst_element_request_pad_simple(streammux, pad_name);
        GstPad *srcpad  = gst_element_get_static_pad(src_bin, "src");
        if (!sinkpad || !srcpad || gst_pad_link(srcpad, sinkpad) != GST_PAD_LINK_OK) {
            g_printerr("[FATAL] Failed linking source %u -> streammux.%s\n", i, pad_name);
            return EXIT_FAILURE;
        }
        gst_object_unref(sinkpad);
        gst_object_unref(srcpad);
    }

    g_object_set(G_OBJECT(streammux),
                 "batch-size", n_src,
                 "width", MUXER_WIDTH, "height", MUXER_HEIGHT,
                 "enable-padding", 1,                 // Maintain aspect ratio for mixed videos!
                 "batched-push-timeout", MUXER_BATCH_TIMEOUT,
                 NULL);
    g_object_set(G_OBJECT(pgie), "config-file-path", pgie_cfg, "batch-size", n_src, NULL);
    g_object_set(G_OBJECT(tracker),
                 "tracker-width", 640, "tracker-height", 384, "gpu-id", 0,
                 "ll-lib-file", TRACKER_LL_LIB, "ll-config-file", TRACKER_LL_CFG,
                 "display-tracking-id", 1,
                 NULL);

    guint rows = (n_src <= 2) ? 1 : 2;
    guint cols = (n_src == 1) ? 1 : 2;
    g_object_set(G_OBJECT(tiler),
                 "rows", rows, "columns", cols,
                 "width", TILER_WIDTH, "height", TILER_HEIGHT,
                 NULL);

    GstCaps *caps = gst_caps_from_string("video/x-raw(memory:NVMM),format=NV12");
    g_object_set(G_OBJECT(enc_caps), "caps", caps, NULL);
    gst_caps_unref(caps);
    g_object_set(G_OBJECT(encoder), "bitrate", 4000000, NULL);
    g_object_set(G_OBJECT(sink), "location", out_mp4, "sync", FALSE, NULL);

    gst_bin_add_many(GST_BIN(pipeline),
                     pgie, tracker, conv1, nvosd, tiler, conv2, enc_caps, encoder,
                     parser_out, muxer, sink, NULL);

    // Official DeepStream order: tiler merges 4 streams -> OSD draws ALL 4 tiles' boxes + HUD!
    if (!gst_element_link_many(streammux, pgie, tracker, tiler, conv1, nvosd,
                               conv2, enc_caps, encoder, parser_out, muxer, sink, NULL))
    {
        g_printerr("[FATAL] Downstream link failed.\n");
        return EXIT_FAILURE;
    }

    // Probe 1 (before tiler): per-camera JSONL, unique IDs, color-coded boxes
    GstPad *tiler_sink = gst_element_get_static_pad(tiler, "sink");
    gst_pad_add_probe(tiler_sink, GST_PAD_PROBE_TYPE_BUFFER, tiler_sink_pad_buffer_probe, &ctx, NULL);
    gst_object_unref(tiler_sink);

    // Probe 2 (before OSD on composite grid): paints all 4 CAM_01..CAM_04 corner banners
    GstPad *osd_sink = gst_element_get_static_pad(nvosd, "sink");
    gst_pad_add_probe(osd_sink, GST_PAD_PROBE_TYPE_BUFFER, osd_grid_probe, &ctx, NULL);
    gst_object_unref(osd_sink);

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    guint bus_watch_id = gst_bus_add_watch(bus, bus_call, loop);
    gst_object_unref(bus);

    g_print("=== Lesson 12: Multi-Source Detection + Tracking (%u cameras, %ux%u grid) ===\n",
            n_src, rows, cols);
    for (guint i = 0; i < n_src; i++) {
        g_print("  CAM_%02u -> %s\n", i + 1, argv[4 + i]);
    }

    if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        g_printerr("[FATAL] PLAYING failed.\n");
        return EXIT_FAILURE;
    }
    g_main_loop_run(loop);

    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(GST_OBJECT(pipeline));
    g_source_remove(bus_watch_id);
    g_main_loop_unref(loop);
    fclose(ctx.jsonl_fp);

    g_print("\n=== Per-Camera Final Summary ===\n");
    for (guint i = 0; i < n_src; i++) {
        g_print("  CAM_%02u: %lu frames | %lu detections | %u UNIQUE tracked IDs\n",
                i + 1, (unsigned long)ctx.frames[i], (unsigned long)ctx.detections[i],
                g_hash_table_size(ctx.unique_ids[i]));
        g_hash_table_destroy(ctx.unique_ids[i]);
    }
    for (guint i = n_src; i < MAX_SOURCES; i++) {
        g_hash_table_destroy(ctx.unique_ids[i]);
    }
    return EXIT_SUCCESS;
}
