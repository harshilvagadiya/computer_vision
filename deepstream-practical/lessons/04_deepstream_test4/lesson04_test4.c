/*
 * Lesson 04: deepstream-test4 (tee + NvDsEventMsgMeta + nvmsgconv Cloud JSON)
 * ---------------------------------------------------------------------------
 * Simple Gujarati summary:
 *   Real smart-city / factory projects ma video server thi cloud (Kafka / MQTT / Azure)
 *   upar alert JSON mokalva pade 6. Aa app batave 6:
 *     1) `tee` element        -> 1 pipeline ne 2 parallel rasta ma tode 6!
 *          Branch A (Video)   -> MP4 save (`out_test4.mp4`)
 *          Branch B (Events)  -> `nvmsgconv` -> JSON cloud payloads (`payloads/<event>.json`)
 *     2) `NvDsEventMsgMeta`   -> C probe darek 30mi frame par 1 event struct frame sathe jode 6.
 *     3) `debug-payload-dir`  -> Kafka broker chalu naa hoy to pan real Kafka-ready JSON disk par save thay!
 */

#include <gst/gst.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "gstnvdsmeta.h"
#include "nvdsmeta_schema.h"

#define MUXER_WIDTH          1280
#define MUXER_HEIGHT         720
#define MUXER_BATCH_TIMEOUT  40000
#define EVENT_INTERVAL       30    // Darek 30mi frame (~1 sec @ 30fps) par cloud event banavo
#define MAX_TS_LEN           32

typedef struct {
    guint64 frames;
    guint64 events_attached;
} AppContext;

// Current UTC ISO-8601 timestamp banave 6 (eg. "2026-12-29T10:30:00.000Z")
static void
generate_ts_rfc3339(char *buf, int buf_size)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tm_utc;
    gmtime_r(&ts.tv_sec, &tm_utc);
    size_t len = strftime(buf, buf_size, "%Y-%m-%dT%H:%M:%S", &tm_utc);
    snprintf(buf + len, buf_size - len, ".%03ldZ", ts.tv_nsec / 1000000L);
}

// DeepStream metadata copy callback (tee branch ma buffer copy thay tyare aa jaruri 6!)
static gpointer
meta_copy_func(gpointer data, gpointer user_data)
{
    (void)user_data;
    NvDsUserMeta *user_meta = (NvDsUserMeta *)data;
    NvDsEventMsgMeta *src = (NvDsEventMsgMeta *)user_meta->user_meta_data;
    NvDsEventMsgMeta *dst = (NvDsEventMsgMeta *)g_memdup2(src, sizeof(NvDsEventMsgMeta));

    if (src->ts)        dst->ts = g_strdup(src->ts);
    if (src->sensorStr) dst->sensorStr = g_strdup(src->sensorStr);
    if (src->objectId)  dst->objectId = g_strdup(src->objectId);
    if (src->extMsgSize > 0 && src->objType == NVDS_OBJECT_TYPE_VEHICLE) {
        NvDsVehicleObject *sv = (NvDsVehicleObject *)src->extMsg;
        NvDsVehicleObject *dv = (NvDsVehicleObject *)g_malloc0(sizeof(NvDsVehicleObject));
        if (sv->type)  dv->type = g_strdup(sv->type);
        if (sv->make)  dv->make = g_strdup(sv->make);
        if (sv->color) dv->color = g_strdup(sv->color);
        dst->extMsg = dv;
        dst->extMsgSize = sizeof(NvDsVehicleObject);
    }
    return dst;
}

// DeepStream metadata free callback (memory leak rokva mandatory 6!)
static void
meta_free_func(gpointer data, gpointer user_data)
{
    (void)user_data;
    NvDsUserMeta *user_meta = (NvDsUserMeta *)data;
    NvDsEventMsgMeta *src = (NvDsEventMsgMeta *)user_meta->user_meta_data;
    g_free(src->ts);
    g_free(src->sensorStr);
    g_free(src->objectId);
    if (src->extMsgSize > 0 && src->objType == NVDS_OBJECT_TYPE_VEHICLE) {
        NvDsVehicleObject *sv = (NvDsVehicleObject *)src->extMsg;
        g_free(sv->type);
        g_free(sv->make);
        g_free(sv->color);
        g_free(sv);
    }
    g_free(src);
}

/*
 * pgie_src_pad_buffer_probe:
 * `nvinfer` pachi ane `tee` pehla darek 30mi frame par 1 detected car/person mate
 * `NvDsEventMsgMeta` banavi ne frame sathe attach kare 6.
 * Aagad Branch B ma `nvmsgconv` aa meta vanchine Kafka-ready JSON banave 6!
 */
static GstPadProbeReturn
pgie_src_pad_buffer_probe(GstPad *pad, GstPadProbeInfo *info, gpointer u_data)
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
        ctx->frames++;

        // Darek 30mi frame par j event moklo (flood naa thay!)
        if ((frame_meta->frame_num % EVENT_INTERVAL) != 0) continue;

        // First vehicle (class 0) or first object in frame
        NvDsObjectMeta *chosen = NULL;
        for (NvDsMetaList *l_obj = frame_meta->obj_meta_list;
             l_obj != NULL; l_obj = l_obj->next)
        {
            NvDsObjectMeta *obj = (NvDsObjectMeta *)(l_obj->data);
            if (obj->class_id == 0) { chosen = obj; break; }
            if (!chosen) chosen = obj;
        }
        if (!chosen) continue;

        NvDsEventMsgMeta *msg_meta = (NvDsEventMsgMeta *)g_malloc0(sizeof(NvDsEventMsgMeta));
        msg_meta->bbox.top    = chosen->rect_params.top;
        msg_meta->bbox.left   = chosen->rect_params.left;
        msg_meta->bbox.width  = chosen->rect_params.width;
        msg_meta->bbox.height = chosen->rect_params.height;
        msg_meta->frameId     = frame_meta->frame_num;
        msg_meta->confidence  = chosen->confidence;
        msg_meta->sensorId    = 0;
        msg_meta->placeId     = 0;
        msg_meta->moduleId    = 0;
        msg_meta->type        = NVDS_EVENT_ENTRY;
        msg_meta->objClassId  = chosen->class_id;
        msg_meta->sensorStr   = g_strdup("CAM_GATE_01");
        msg_meta->ts          = (gchar *)g_malloc0(MAX_TS_LEN);
        generate_ts_rfc3339(msg_meta->ts, MAX_TS_LEN);

        if (chosen->class_id == 0) {
            msg_meta->objType = NVDS_OBJECT_TYPE_VEHICLE;
            NvDsVehicleObject *v = (NvDsVehicleObject *)g_malloc0(sizeof(NvDsVehicleObject));
            v->type  = g_strdup("car");
            v->make  = g_strdup("unknown");
            v->color = g_strdup("unknown");
            msg_meta->extMsg = v;
            msg_meta->extMsgSize = sizeof(NvDsVehicleObject);
        } else {
            msg_meta->objType = NVDS_OBJECT_TYPE_PERSON;
        }

        NvDsUserMeta *user_meta = nvds_acquire_user_meta_from_pool(batch_meta);
        if (user_meta) {
            user_meta->user_meta_data          = msg_meta;
            user_meta->base_meta.meta_type     = NVDS_EVENT_MSG_META;
            user_meta->base_meta.copy_func     = (NvDsMetaCopyFunc)meta_copy_func;
            user_meta->base_meta.release_func  = (NvDsMetaReleaseFunc)meta_free_func;
            nvds_add_user_meta_to_frame(frame_meta, user_meta);
            ctx->events_attached++;
        } else {
            g_free(msg_meta->ts);
            g_free(msg_meta->sensorStr);
            if (msg_meta->extMsg) g_free(msg_meta->extMsg);
            g_free(msg_meta);
        }
    }
    return GST_PAD_PROBE_OK;
}

static gboolean
bus_call(GstBus *bus, GstMessage *msg, gpointer data)
{
    (void)bus;
    GMainLoop *loop = (GMainLoop *)data;
    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_EOS:
            g_print("[BUS] EOS reached — MP4 & cloud JSON payloads finalized.\n");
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
    if (argc != 6) {
        g_printerr("Usage: %s <input.h264> <pgie.txt> <msgconv.txt> <out.mp4> <payload_dir>\n", argv[0]);
        return EXIT_FAILURE;
    }

    AppContext ctx = {0};
    gst_init(&argc, &argv);
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);

    // Core + tee + Branch A (MP4 video) + Branch B (nvmsgconv -> JSON payloads -> fakesink)
    GstElement *pipeline   = gst_pipeline_new("lesson04-test4-pipeline");
    GstElement *source     = gst_element_factory_make("filesrc",        "file-source");
    GstElement *parser_in  = gst_element_factory_make("h264parse",      "h264-parser-in");
    GstElement *decoder    = gst_element_factory_make("nvv4l2decoder",  "nv-decoder");
    GstElement *streammux  = gst_element_factory_make("nvstreammux",    "stream-muxer");
    GstElement *pgie       = gst_element_factory_make("nvinfer",        "primary-detector");
    GstElement *tee        = gst_element_factory_make("tee",            "nvsink-tee");     // NAVU: splitter!

    // Branch A: Video MP4
    GstElement *q_vid      = gst_element_factory_make("queue",          "queue-video");
    GstElement *conv1      = gst_element_factory_make("nvvideoconvert", "conv-pre-osd");
    GstElement *nvosd      = gst_element_factory_make("nvdsosd",        "nv-osd");
    GstElement *conv2      = gst_element_factory_make("nvvideoconvert", "conv-pre-enc");
    GstElement *enc_caps   = gst_element_factory_make("capsfilter",     "enc-nv12-caps");
    GstElement *encoder    = gst_element_factory_make("nvv4l2h264enc",  "nv-h264-enc");
    GstElement *parser_out = gst_element_factory_make("h264parse",      "h264-parser-out");
    GstElement *muxer      = gst_element_factory_make("qtmux",          "mp4-muxer");
    GstElement *filesink   = gst_element_factory_make("filesink",       "file-sink");

    // Branch B: Cloud JSON payload converter (Kafka vagar `debug-payload-dir` ma save thay!)
    GstElement *q_msg      = gst_element_factory_make("queue",          "queue-msg");
    GstElement *msgconv    = gst_element_factory_make("nvmsgconv",      "nvmsg-converter"); // NAVU: JSON builder!
    GstElement *fakesink   = gst_element_factory_make("fakesink",       "msg-fakesink");

    if (!pipeline || !source || !parser_in || !decoder || !streammux || !pgie || !tee ||
        !q_vid || !conv1 || !nvosd || !conv2 || !enc_caps || !encoder || !parser_out || !muxer || !filesink ||
        !q_msg || !msgconv || !fakesink)
    {
        g_printerr("[FATAL] Element creation failed.\n");
        return EXIT_FAILURE;
    }

    g_object_set(G_OBJECT(source), "location", argv[1], NULL);
    g_object_set(G_OBJECT(streammux), "batch-size", 1, "width", MUXER_WIDTH, "height", MUXER_HEIGHT,
                 "batched-push-timeout", MUXER_BATCH_TIMEOUT, NULL);
    g_object_set(G_OBJECT(pgie), "config-file-path", argv[2], NULL);

    g_object_set(G_OBJECT(msgconv),
                 "config",            argv[3],
                 "payload-type",      0,         // 0 = PAYLOAD_DEEPSTREAM standard schema JSON
                 "frame-interval",    EVENT_INTERVAL,
                 "debug-payload-dir", argv[5],   // Disk par JSON payload files dump karo!
                 NULL);
    g_object_set(G_OBJECT(fakesink), "sync", FALSE, NULL);

    GstCaps *caps = gst_caps_from_string("video/x-raw(memory:NVMM),format=NV12");
    g_object_set(G_OBJECT(enc_caps), "caps", caps, NULL);
    gst_caps_unref(caps);
    g_object_set(G_OBJECT(encoder), "bitrate", 3000000, NULL);
    g_object_set(G_OBJECT(filesink), "location", argv[4], "sync", FALSE, NULL);

    gst_bin_add_many(GST_BIN(pipeline),
                     source, parser_in, decoder, streammux, pgie, tee,
                     q_vid, conv1, nvosd, conv2, enc_caps, encoder, parser_out, muxer, filesink,
                     q_msg, msgconv, fakesink, NULL);

    gst_element_link_many(source, parser_in, decoder, NULL);
    GstPad *mux_sink = gst_element_request_pad_simple(streammux, "sink_0");
    GstPad *dec_src  = gst_element_get_static_pad(decoder, "src");
    gst_pad_link(dec_src, mux_sink);
    gst_object_unref(mux_sink);
    gst_object_unref(dec_src);

    if (!gst_element_link_many(streammux, pgie, tee, NULL) ||
        !gst_element_link_many(q_vid, conv1, nvosd, conv2, enc_caps, encoder, parser_out, muxer, filesink, NULL) ||
        !gst_element_link_many(q_msg, msgconv, fakesink, NULL))
    {
        g_printerr("[FATAL] Pipeline link failed.\n"); return EXIT_FAILURE;
    }

    // `tee` thi 2 request pads (`src_0`, `src_1`) banavi ne Branch A ane Branch B sathe jodo!
    GstPad *tee_vid = gst_element_request_pad_simple(tee, "src_%u");
    GstPad *tee_msg = gst_element_request_pad_simple(tee, "src_%u");
    GstPad *qv_sink = gst_element_get_static_pad(q_vid, "sink");
    GstPad *qm_sink = gst_element_get_static_pad(q_msg, "sink");
    if (gst_pad_link(tee_vid, qv_sink) != GST_PAD_LINK_OK ||
        gst_pad_link(tee_msg, qm_sink) != GST_PAD_LINK_OK)
    {
        g_printerr("[FATAL] tee branch link failed.\n"); return EXIT_FAILURE;
    }
    gst_object_unref(qv_sink);
    gst_object_unref(qm_sink);

    // Probe attaches to PGIE src pad (BEFORE tee splits!)
    GstPad *pgie_src = gst_element_get_static_pad(pgie, "src");
    gst_pad_add_probe(pgie_src, GST_PAD_PROBE_TYPE_BUFFER, pgie_src_pad_buffer_probe, &ctx, NULL);
    gst_object_unref(pgie_src);

    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    guint bus_watch_id = gst_bus_add_watch(bus, bus_call, loop);
    gst_object_unref(bus);

    g_print("=== Lesson 04: Starting deepstream-test4 (tee + nvmsgconv JSON) ===\n");
    if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        g_printerr("[FATAL] PLAYING failed.\n"); return EXIT_FAILURE;
    }
    g_main_loop_run(loop);

    gst_element_release_request_pad(tee, tee_vid);
    gst_element_release_request_pad(tee, tee_msg);
    gst_object_unref(tee_vid);
    gst_object_unref(tee_msg);
    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(GST_OBJECT(pipeline));
    g_source_remove(bus_watch_id);
    g_main_loop_unref(loop);

    g_print("=== Finished: %lu frames, %lu NvDsEventMsgMeta events attached ===\n",
            (unsigned long)ctx.frames, (unsigned long)ctx.events_attached);
    return EXIT_SUCCESS;
}
