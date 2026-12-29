/*
 * Lesson 03: deepstream-test3 (Multi-Stream + uridecodebin + nvmultistreamtiler)
 * ------------------------------------------------------------------------------
 * Simple Gujarati summary:
 *   Lesson 01/02 ma 1 j video file hati. Real CCTV ma 2, 4, 16 camera ek sathe hoy 6!
 *   Lesson 03 shikhave 6:
 *     1) `uridecodebin`        -> MP4 / RTSP / HTTP / H.264 kai pan hoy, auto demux + GPU decode!
 *     2) Dynamic `pad-added`   -> `uridecodebin` pehla video stream shode 6, pachi signal thi pad jode 6.
 *     3) `nvstreammux` (b=2)   -> 2 alag video ne 1 j GPU batch ma mix kare 6 (`sink_0`, `sink_1`).
 *     4) `nvmultistreamtiler`  -> 2 alag video ne ek 1x2 side-by-side grid ma combine kare 6!
 *
 * Pipeline:
 *   uridecodebin(0) --(pad-added)--> sink_0 \
 *                                            [nvstreammux b=2] -> [nvinfer b=2]
 *   uridecodebin(1) --(pad-added)--> sink_1 /      -> [nvmultistreamtiler 1x2]
 *                                                  -> [nvvideoconvert] -> [nvdsosd]
 *                                                  -> [NV12] -> [nvv4l2h264enc] -> [qtmux] -> [filesink]
 */

#include <gst/gst.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gstnvdsmeta.h"

#define MUXER_WIDTH          1280
#define MUXER_HEIGHT         720
#define MUXER_BATCH_TIMEOUT  40000
#define TILER_WIDTH          1280   // Final grid video width
#define TILER_HEIGHT         360    // 2 side-by-side 640x360 tiles (1x2 layout)
#define MAX_SOURCES          4      // Max 4 sources safe default (GTX 1650 mate 2 best)

typedef struct {
    guint64 batches;
    guint64 per_src_frames[MAX_SOURCES];
    guint64 per_src_objs[MAX_SOURCES];
    FILE   *jsonl_fp;
} AppContext;

/*
 * cb_newpad: Dynamic pad callback!
 * Kem lakhi? `uridecodebin` video file khole e pehla ene khabar nathi hoti ke file ma
 * audio 6 ke video ke H264 ke H265. Stream male tyare GStreamer aa function call kare 6!
 */
static void
cb_newpad(GstElement *decodebin, GstPad *pad, gpointer user_data)
{
    (void)decodebin;
    GstElement *source_bin = (GstElement *)user_data;
    GstCaps *caps = gst_pad_get_current_caps(pad);
    if (!caps) caps = gst_pad_query_caps(pad, NULL);

    const GstStructure *str = gst_caps_get_structure(caps, 0);
    const gchar *name = gst_structure_get_name(str);

    // Khali VIDEO stream j connect karo (audio skip karo!)
    if (!strncmp(name, "video", 5)) {
        GstCapsFeatures *features = gst_caps_get_features(caps, 0);
        // Confirm karo ke decoder e GPU memory (`memory:NVMM`) aapi 6
        if (gst_caps_features_contains(features, "memory:NVMM")) {
            GstPad *bin_ghost_pad = gst_element_get_static_pad(source_bin, "src");
            if (!gst_ghost_pad_set_target(GST_GHOST_PAD(bin_ghost_pad), pad)) {
                g_printerr("[WARN] Failed to link decoder src pad to source bin ghost pad.\n");
            }
            gst_object_unref(bin_ghost_pad);
        }
    }
    gst_caps_unref(caps);
}

/*
 * create_source_bin: Ek camera/URI mate reusable wrapper GstBin banave 6.
 * `source-id=0, 1, ...` alag-alag source banava ek j clean factory function!
 */
static GstElement *
create_source_bin(guint index, const gchar *uri)
{
    gchar bin_name[32];
    snprintf(bin_name, sizeof(bin_name), "source-bin-%02u", index);
    GstElement *bin = gst_bin_new(bin_name);
    GstElement *uri_decode_bin = gst_element_factory_make("uridecodebin", "uri-decode-bin");
    if (!bin || !uri_decode_bin) return NULL;

    g_object_set(G_OBJECT(uri_decode_bin), "uri", uri, NULL);
    // Ghost pad = bin no baharno door — andar `cb_newpad` ma ene decoder sathe jodshu
    gst_element_add_pad(bin, gst_ghost_pad_new_no_target("src", GST_PAD_SRC));
    g_signal_connect(G_OBJECT(uri_decode_bin), "pad-added", G_CALLBACK(cb_newpad), bin);
    gst_bin_add(GST_BIN(bin), uri_decode_bin);
    return bin;
}

/*
 * tiler_sink_pad_probe:
 * Aa probe `nvmultistreamtiler` ni PEHLA lage 6!
 * Kem pehla? Tiler pachi badha camera ek j image bani jay 6 — pehla alag-alag `source_id`
 * (stream 0 vs stream 1) no count ane metadata mali jay 6!
 */
static GstPadProbeReturn
tiler_sink_pad_probe(GstPad *pad, GstPadProbeInfo *info, gpointer u_data)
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
        guint cars = 0, persons = 0, total = 0;

        for (NvDsMetaList *l_obj = frame_meta->obj_meta_list;
             l_obj != NULL; l_obj = l_obj->next)
        {
            NvDsObjectMeta *obj = (NvDsObjectMeta *)(l_obj->data);
            if (obj->class_id == 0) cars++;
            if (obj->class_id == 2) persons++;
            total++;
        }

        if (sid < MAX_SOURCES) {
            ctx->per_src_frames[sid]++;
            ctx->per_src_objs[sid] += total;
        }
        if (ctx->jsonl_fp) {
            fprintf(ctx->jsonl_fp,
                    "{\"source_id\":%u,\"frame\":%u,\"cars\":%u,\"persons\":%u,\"total\":%u}\n",
                    sid, frame_meta->frame_num, cars, persons, total);
        }
        if (frame_meta->frame_num % 150 == 0) {
            g_print("[Lesson 03] Stream %u | Frame %4u | cars=%2u persons=%2u\n",
                    sid, frame_meta->frame_num, cars, persons);
        }
    }
    ctx->batches++;
    return GST_PAD_PROBE_OK;
}

static gboolean
bus_call(GstBus *bus, GstMessage *msg, gpointer data)
{
    (void)bus;
    GMainLoop *loop = (GMainLoop *)data;
    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_EOS:
            g_print("[BUS] All streams reached EOS — MP4 finalized.\n");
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
        g_printerr("Usage: %s <pgie_b2.txt> <out.mp4> <out.jsonl> <uri1> [uri2 ...]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const char *pgie_cfg  = argv[1];
    const char *out_mp4   = argv[2];
    const char *out_jsonl = argv[3];
    guint num_sources     = (guint)(argc - 4);
    if (num_sources > MAX_SOURCES) num_sources = MAX_SOURCES;

    AppContext ctx = {0};
    ctx.jsonl_fp = fopen(out_jsonl, "w");
    if (!ctx.jsonl_fp) { perror("open jsonl"); return EXIT_FAILURE; }

    gst_init(&argc, &argv);
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);

    GstElement *pipeline   = gst_pipeline_new("lesson03-test3-pipeline");
    GstElement *streammux  = gst_element_factory_make("nvstreammux",        "stream-muxer");
    GstElement *pgie       = gst_element_factory_make("nvinfer",            "primary-detector");
    GstElement *tiler      = gst_element_factory_make("nvmultistreamtiler", "nvtiler");  // NAVU: grid maker!
    GstElement *conv1      = gst_element_factory_make("nvvideoconvert",     "conv-pre-osd");
    GstElement *nvosd      = gst_element_factory_make("nvdsosd",            "nv-osd");
    GstElement *conv2      = gst_element_factory_make("nvvideoconvert",     "conv-pre-enc");
    GstElement *enc_caps   = gst_element_factory_make("capsfilter",         "enc-nv12-caps");
    GstElement *encoder    = gst_element_factory_make("nvv4l2h264enc",      "nv-h264-enc");
    GstElement *parser_out = gst_element_factory_make("h264parse",          "h264-parser-out");
    GstElement *muxer      = gst_element_factory_make("qtmux",              "mp4-muxer");
    GstElement *sink       = gst_element_factory_make("filesink",           "file-sink");

    if (!pipeline || !streammux || !pgie || !tiler || !conv1 || !nvosd ||
        !conv2 || !enc_caps || !encoder || !parser_out || !muxer || !sink)
    {
        g_printerr("[FATAL] Element creation failed.\n");
        fclose(ctx.jsonl_fp);
        return EXIT_FAILURE;
    }

    // Add muxer first, then create 1 source_bin per input URI and link to mux.sink_<i>!
    gst_bin_add(GST_BIN(pipeline), streammux);
    for (guint i = 0; i < num_sources; i++) {
        GstElement *src_bin = create_source_bin(i, argv[4 + i]);
        if (!src_bin) { g_printerr("[FATAL] source bin %u failed\n", i); return EXIT_FAILURE; }
        gst_bin_add(GST_BIN(pipeline), src_bin);

        gchar pad_name[16];
        snprintf(pad_name, sizeof(pad_name), "sink_%u", i);
        GstPad *sinkpad = gst_element_request_pad_simple(streammux, pad_name);
        GstPad *srcpad  = gst_element_get_static_pad(src_bin, "src");
        if (!sinkpad || !srcpad || gst_pad_link(srcpad, sinkpad) != GST_PAD_LINK_OK) {
            g_printerr("[FATAL] Could not link source %u -> streammux.%s\n", i, pad_name);
            return EXIT_FAILURE;
        }
        gst_object_unref(sinkpad);
        gst_object_unref(srcpad);
    }

    g_object_set(G_OBJECT(streammux),
                 "batch-size", num_sources,
                 "width", MUXER_WIDTH, "height", MUXER_HEIGHT,
                 "batched-push-timeout", MUXER_BATCH_TIMEOUT, NULL);
    g_object_set(G_OBJECT(pgie), "config-file-path", pgie_cfg, "batch-size", num_sources, NULL);

    // Tiler rows x cols (2 streams -> 1 row x 2 cols; 3-4 streams -> 2x2!)
    guint rows = (num_sources <= 2) ? 1 : 2;
    guint cols = (num_sources == 1) ? 1 : 2;
    g_object_set(G_OBJECT(tiler),
                 "rows", rows, "columns", cols,
                 "width", TILER_WIDTH, "height", TILER_HEIGHT,
                 "show-source", 1, // Darek tile upar source index show karo (0, 1...)
                 NULL);

    GstCaps *caps = gst_caps_from_string("video/x-raw(memory:NVMM),format=NV12");
    g_object_set(G_OBJECT(enc_caps), "caps", caps, NULL);
    gst_caps_unref(caps);
    g_object_set(G_OBJECT(encoder), "bitrate", 3000000, NULL);
    g_object_set(G_OBJECT(sink), "location", out_mp4, "sync", FALSE, NULL);

    gst_bin_add_many(GST_BIN(pipeline),
                     pgie, tiler, conv1, nvosd, conv2, enc_caps, encoder, parser_out, muxer, sink, NULL);
    if (!gst_element_link_many(streammux, pgie, tiler, conv1, nvosd,
                               conv2, enc_caps, encoder, parser_out, muxer, sink, NULL))
    {
        g_printerr("[FATAL] Downstream link failed.\n"); return EXIT_FAILURE;
    }

    // Probe attaches to TILER sink pad (BEFORE streams are merged into 1 grid frame!)
    GstPad *tiler_sink = gst_element_get_static_pad(tiler, "sink");
    gst_pad_add_probe(tiler_sink, GST_PAD_PROBE_TYPE_BUFFER, tiler_sink_pad_probe, &ctx, NULL);
    gst_object_unref(tiler_sink);

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    guint bus_watch_id = gst_bus_add_watch(bus, bus_call, loop);
    gst_object_unref(bus);

    g_print("=== Lesson 03: Starting deepstream-test3 (%u streams, %ux%u grid) ===\n",
            num_sources, rows, cols);
    if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        g_printerr("[FATAL] PLAYING failed.\n"); return EXIT_FAILURE;
    }
    g_main_loop_run(loop);

    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(GST_OBJECT(pipeline));
    g_source_remove(bus_watch_id);
    g_main_loop_unref(loop);
    fclose(ctx.jsonl_fp);

    g_print("=== Finished: %lu batches ===\n", (unsigned long)ctx.batches);
    for (guint i = 0; i < num_sources; i++) {
        g_print("  Stream %u: %lu frames, %lu detections\n",
                i, (unsigned long)ctx.per_src_frames[i], (unsigned long)ctx.per_src_objs[i]);
    }
    return EXIT_SUCCESS;
}
