/*
 * Lesson 06: deepstream-nvdsanalytics-test (ROI, Line-Crossing, Overcrowding, Direction)
 * --------------------------------------------------------------------------------------
 * C++ kem vapryu? `nvds_analytics_meta.h` ma C++ `std::map` / `std::vector` / `std::string` 6!
 *
 * Pipeline:
 *   filesrc -> h264parse -> nvv4l2decoder -(src)->(sink_0) nvstreammux
 *     -> nvinfer (PGIE) -> nvtracker (NvDCF, ID mate JARURI!)
 *     -> nvdsanalytics (ROI + line crossing + crowding + direction!)
 *     -> nvvideoconvert -> nvdsosd -> NV12 -> nvv4l2h264enc -> h264parse -> qtmux -> filesink
 */

#include <gst/gst.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <string>
#include "gstnvdsmeta.h"
#include "nvds_analytics_meta.h"

#define MUXER_WIDTH          1280
#define MUXER_HEIGHT         720
#define MUXER_BATCH_TIMEOUT  40000
#define TRACKER_LL_LIB  "/opt/nvidia/deepstream/deepstream/lib/libnvds_nvmultiobjecttracker.so"
#define TRACKER_LL_CFG  "/opt/nvidia/deepstream/deepstream/samples/configs/deepstream-app/config_tracker_NvDCF_perf.yml"

struct AppContext {
    guint64 frames = 0;
    FILE   *jsonl_fp = nullptr;
};

// `nvdsanalytics` pachi frame user meta + object user meta read karva nu probe
static GstPadProbeReturn
analytics_probe(GstPad *pad, GstPadProbeInfo *info, gpointer u_data)
{
    (void)pad;
    AppContext *ctx = static_cast<AppContext *>(u_data);
    GstBuffer *buf = GST_PAD_PROBE_INFO_BUFFER(info);
    if (!buf) return GST_PAD_PROBE_OK;

    NvDsBatchMeta *batch_meta = gst_buffer_get_nvds_batch_meta(buf);
    if (!batch_meta) return GST_PAD_PROBE_OK;

    for (NvDsMetaList *l_frame = batch_meta->frame_meta_list;
         l_frame != nullptr; l_frame = l_frame->next)
    {
        NvDsFrameMeta *frame_meta = static_cast<NvDsFrameMeta *>(l_frame->data);
        uint32_t roi_cnt = 0;
        uint32_t lc_cum  = 0;
        uint32_t lc_curr = 0;
        bool oc_alert    = false;

        // 1) Frame-level analytics metadata (`NVDS_USER_FRAME_META_NVDSANALYTICS`)
        for (NvDsMetaList *l_user = frame_meta->frame_user_meta_list;
             l_user != nullptr; l_user = l_user->next)
        {
            NvDsUserMeta *um = static_cast<NvDsUserMeta *>(l_user->data);
            if (um->base_meta.meta_type != NVDS_USER_FRAME_META_NVDSANALYTICS) continue;

            auto *meta = static_cast<NvDsAnalyticsFrameMeta *>(um->user_meta_data);
            for (const auto &kv : meta->objInROIcnt)  roi_cnt += kv.second;
            for (const auto &kv : meta->objLCCumCnt)  lc_cum  += kv.second;
            for (const auto &kv : meta->objLCCurrCnt) lc_curr += kv.second;
            for (const auto &kv : meta->ocStatus)     if (kv.second) oc_alert = true;
        }

        if (ctx->jsonl_fp) {
            fprintf(ctx->jsonl_fp,
                    "{\"frame\":%u,\"roi_count\":%u,\"line_cross_cum\":%u,\"line_cross_curr\":%u,\"overcrowding\":%s}\n",
                    frame_meta->frame_num, roi_cnt, lc_cum, lc_curr, oc_alert ? "true" : "false");
        }
        if (frame_meta->frame_num % 150 == 0 || lc_curr > 0) {
            g_print("[Lesson 06] Frame %4u | ROI=%2u | LineCross(curr=%u, total=%u) | Crowd=%s\n",
                    frame_meta->frame_num, roi_cnt, lc_curr, lc_cum, oc_alert ? "YES" : "no");
        }
        ctx->frames++;
    }
    return GST_PAD_PROBE_OK;
}

static gboolean
bus_call(GstBus *bus, GstMessage *msg, gpointer data)
{
    (void)bus;
    GMainLoop *loop = static_cast<GMainLoop *>(data);
    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_EOS:
            g_print("[BUS] EOS reached — MP4 & analytics JSONL finalized.\n");
            g_main_loop_quit(loop);
            break;
        case GST_MESSAGE_ERROR: {
            gchar *debug = nullptr;
            GError *err = nullptr;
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
    if (argc != 6) {
        g_printerr("Usage: %s <input.h264> <pgie.txt> <analytics.txt> <out.mp4> <out.jsonl>\n", argv[0]);
        return EXIT_FAILURE;
    }

    AppContext ctx;
    ctx.jsonl_fp = fopen(argv[5], "w");
    if (!ctx.jsonl_fp) { perror("open jsonl"); return EXIT_FAILURE; }

    gst_init(&argc, &argv);
    GMainLoop *loop = g_main_loop_new(nullptr, FALSE);

    GstElement *pipeline   = gst_pipeline_new("lesson06-analytics-pipeline");
    GstElement *source     = gst_element_factory_make("filesrc",        "file-source");
    GstElement *parser_in  = gst_element_factory_make("h264parse",      "h264-parser-in");
    GstElement *decoder    = gst_element_factory_make("nvv4l2decoder",  "nv-decoder");
    GstElement *streammux  = gst_element_factory_make("nvstreammux",    "stream-muxer");
    GstElement *pgie       = gst_element_factory_make("nvinfer",        "primary-detector");
    GstElement *tracker    = gst_element_factory_make("nvtracker",      "object-tracker");   // Line-cross mate tracking ID jaruri!
    GstElement *analytics  = gst_element_factory_make("nvdsanalytics",  "nvds-analytics");   // NAVU: ROI/line/crowd!
    GstElement *conv1      = gst_element_factory_make("nvvideoconvert", "conv-pre-osd");
    GstElement *nvosd      = gst_element_factory_make("nvdsosd",        "nv-osd");
    GstElement *conv2      = gst_element_factory_make("nvvideoconvert", "conv-pre-enc");
    GstElement *enc_caps   = gst_element_factory_make("capsfilter",     "enc-nv12-caps");
    GstElement *encoder    = gst_element_factory_make("nvv4l2h264enc",  "nv-h264-enc");
    GstElement *parser_out = gst_element_factory_make("h264parse",      "h264-parser-out");
    GstElement *muxer      = gst_element_factory_make("qtmux",          "mp4-muxer");
    GstElement *sink       = gst_element_factory_make("filesink",       "file-sink");

    if (!pipeline || !source || !parser_in || !decoder || !streammux || !pgie || !tracker ||
        !analytics || !conv1 || !nvosd || !conv2 || !enc_caps || !encoder || !parser_out || !muxer || !sink)
    {
        g_printerr("[FATAL] Element creation failed.\n");
        fclose(ctx.jsonl_fp);
        return EXIT_FAILURE;
    }

    g_object_set(G_OBJECT(source), "location", argv[1], nullptr);
    g_object_set(G_OBJECT(streammux), "batch-size", 1, "width", MUXER_WIDTH, "height", MUXER_HEIGHT,
                 "batched-push-timeout", MUXER_BATCH_TIMEOUT, nullptr);
    g_object_set(G_OBJECT(pgie), "config-file-path", argv[2], nullptr);
    g_object_set(G_OBJECT(tracker),
                 "tracker-width", 640, "tracker-height", 384, "gpu-id", 0,
                 "ll-lib-file", TRACKER_LL_LIB, "ll-config-file", TRACKER_LL_CFG, nullptr);
    g_object_set(G_OBJECT(analytics), "config-file", argv[3], "enable", 1, nullptr);

    GstCaps *caps = gst_caps_from_string("video/x-raw(memory:NVMM),format=NV12");
    g_object_set(G_OBJECT(enc_caps), "caps", caps, nullptr);
    gst_caps_unref(caps);
    g_object_set(G_OBJECT(encoder), "bitrate", 3000000, nullptr);
    g_object_set(G_OBJECT(sink), "location", argv[4], "sync", FALSE, nullptr);

    gst_bin_add_many(GST_BIN(pipeline),
                     source, parser_in, decoder, streammux, pgie, tracker, analytics,
                     conv1, nvosd, conv2, enc_caps, encoder, parser_out, muxer, sink, nullptr);

    gst_element_link_many(source, parser_in, decoder, nullptr);
    GstPad *mux_sink = gst_element_request_pad_simple(streammux, "sink_0");
    GstPad *dec_src  = gst_element_get_static_pad(decoder, "src");
    gst_pad_link(dec_src, mux_sink);
    gst_object_unref(mux_sink);
    gst_object_unref(dec_src);

    if (!gst_element_link_many(streammux, pgie, tracker, analytics,
                               conv1, nvosd, conv2, enc_caps, encoder, parser_out, muxer, sink, nullptr))
    {
        g_printerr("[FATAL] Pipeline link failed.\n"); return EXIT_FAILURE;
    }

    // Probe attaches to `nvdsanalytics` SRC pad (jethi ROI/line counts read kari sakay!)
    GstPad *an_src = gst_element_get_static_pad(analytics, "src");
    gst_pad_add_probe(an_src, GST_PAD_PROBE_TYPE_BUFFER, analytics_probe, &ctx, nullptr);
    gst_object_unref(an_src);

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    guint bus_watch_id = gst_bus_add_watch(bus, bus_call, loop);
    gst_object_unref(bus);

    g_print("=== Lesson 06: Starting nvdsanalytics (ROI + Line Crossing + Overcrowding) ===\n");
    if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        g_printerr("[FATAL] PLAYING failed.\n"); return EXIT_FAILURE;
    }
    g_main_loop_run(loop);

    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(GST_OBJECT(pipeline));
    g_source_remove(bus_watch_id);
    g_main_loop_unref(loop);
    fclose(ctx.jsonl_fp);

    g_print("=== Finished: %lu frames analyzed ===\n", (unsigned long)ctx.frames);
    return EXIT_SUCCESS;
}
