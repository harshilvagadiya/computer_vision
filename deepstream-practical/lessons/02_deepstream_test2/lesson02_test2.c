/*
 * Lesson 02: deepstream-test2 (Tracker + Secondary GIE Classifiers)
 * -----------------------------------------------------------------
 * Simple Gujarati summary:
 *   Lesson 01 ma khali detection hatu (darek frame ma car/person navu ganatu hatu — koi ID natu).
 *   Lesson 02 ma apde 3 navi powerful vastu add kariye 6:
 *     1) `nvtracker` (NvDCF)     -> Darek car/person ne ek PAKKU `object_id` aape 6 across frames!
 *     2) `sgie1` (VehicleMake)   -> Car crop karine enu make (Honda, Toyota, Ford...) shode 6.
 *     3) `sgie2` (VehicleTypes)  -> Car crop karine enu type (Sedan, SUV, Truck...) shode 6.
 *
 * Pipeline (zero-copy GPU memory:NVMM):
 *   filesrc -> h264parse -> nvv4l2decoder -(src)->(sink_0) nvstreammux
 *     -> pgie (detector) -> nvtracker -> sgie1 (make) -> sgie2 (type)
 *     -> nvvideoconvert -> nvdsosd -> nvvideoconvert (NV12)
 *     -> nvv4l2h264enc -> h264parse -> qtmux -> filesink
 */

#include <gst/gst.h>          // GStreamer core library
#include <glib.h>             // GLib loop ane basic types
#include <stdio.h>            // File writing (JSONL) ane print functions
#include <stdlib.h>           // EXIT_SUCCESS / EXIT_FAILURE
#include "gstnvdsmeta.h"      // DeepStream metadata structs (NvDsObjectMeta, NvDsClassifierMeta...)

#define MAX_HUD_TEXT_LEN     160    // Top-left HUD text buffer size
#define MUXER_WIDTH          1280   // Output frame width
#define MUXER_HEIGHT         720    // Output frame height
#define MUXER_BATCH_TIMEOUT  40000  // 40 ms batch timeout

#define CLASS_VEHICLE        0      // 0 = car
#define CLASS_TWOWHEELER     1      // 1 = bicycle
#define CLASS_PERSON         2      // 2 = person

// Real DeepStream 9.2 tracker library + config path (container ni andar)
#define TRACKER_LL_LIB  "/opt/nvidia/deepstream/deepstream/lib/libnvds_nvmultiobjecttracker.so"
#define TRACKER_LL_CFG  "/opt/nvidia/deepstream/deepstream/samples/configs/deepstream-app/config_tracker_NvDCF_perf.yml"

// Shared state struct (global variable naa vaparva mate)
typedef struct {
    guint64 frame_number;    // Processed frame count
    guint64 total_objects;   // Total detections across frames
    FILE   *jsonl_fp;        // JSONL output file pointer
} AppContext;

// JSON safe string helper (quote/backslash escape kare 6)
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

/*
 * osd_sink_pad_buffer_probe
 * -------------------------
 * Aa probe `nvdsosd` ni pehla lage 6 — atyare PGIE (detection), nvtracker (object_id),
 * ane SGIE1/SGIE2 (make/type classification) BADHU complete thai gayu hoy 6!
 */
static GstPadProbeReturn
osd_sink_pad_buffer_probe(GstPad *pad, GstPadProbeInfo *info, gpointer u_data)
{
    (void)pad;
    AppContext *ctx = (AppContext *)u_data;
    GstBuffer  *buf = GST_PAD_PROBE_INFO_BUFFER(info);
    if (!buf) return GST_PAD_PROBE_OK;

    NvDsBatchMeta *batch_meta = gst_buffer_get_nvds_batch_meta(buf);
    if (!batch_meta) return GST_PAD_PROBE_OK;

    for (NvDsMetaList *l_frame = batch_meta->frame_meta_list;
         l_frame != NULL; l_frame = l_frame->next)
    {
        NvDsFrameMeta *frame_meta = (NvDsFrameMeta *)(l_frame->data);
        guint vehicle_count = 0, person_count = 0, classified_count = 0, frame_objs = 0;

        if (ctx->jsonl_fp) {
            fprintf(ctx->jsonl_fp, "{\"frame\":%u,\"objects\":[", frame_meta->frame_num);
        }

        for (NvDsMetaList *l_obj = frame_meta->obj_meta_list;
             l_obj != NULL; l_obj = l_obj->next)
        {
            NvDsObjectMeta *obj_meta = (NvDsObjectMeta *)(l_obj->data);
            if (obj_meta->class_id == CLASS_VEHICLE) vehicle_count++;
            if (obj_meta->class_id == CLASS_PERSON)  person_count++;

            // SGIE1 (unique_id=2) ane SGIE2 (unique_id=3) na classification results ahi male 6!
            const char *veh_make = "";
            const char *veh_type = "";
            for (NvDsMetaList *l_cls = obj_meta->classifier_meta_list;
                 l_cls != NULL; l_cls = l_cls->next)
            {
                NvDsClassifierMeta *cls_meta = (NvDsClassifierMeta *)(l_cls->data);
                // Darek classifier ma label_info_list ni andar top predicted label hoy 6
                for (NvDsMetaList *l_lbl = cls_meta->label_info_list;
                     l_lbl != NULL; l_lbl = l_lbl->next)
                {
                    NvDsLabelInfo *lbl = (NvDsLabelInfo *)(l_lbl->data);
                    if (lbl->result_label[0] != '\0') {
                        if (cls_meta->unique_component_id == 2) veh_make = lbl->result_label; // SGIE1
                        if (cls_meta->unique_component_id == 3) veh_type = lbl->result_label; // SGIE2
                    }
                }
            }
            if (veh_make[0] != '\0' || veh_type[0] != '\0') classified_count++;

            // JSONL ma `track_id` (obj_meta->object_id) + `make` + `type` pan save karo!
            if (ctx->jsonl_fp) {
                if (frame_objs > 0) fputc(',', ctx->jsonl_fp);
                const char *lbl = (obj_meta->obj_label[0] != '\0') ? obj_meta->obj_label : "unknown";
                fprintf(ctx->jsonl_fp,
                        "{\"track_id\":%lu,\"class_id\":%d,\"label\":",
                        (unsigned long)obj_meta->object_id, obj_meta->class_id);
                write_json_escaped(ctx->jsonl_fp, lbl);
                fprintf(ctx->jsonl_fp, ",\"conf\":%.4f,\"make\":", obj_meta->confidence);
                write_json_escaped(ctx->jsonl_fp, veh_make);
                fputs(",\"veh_type\":", ctx->jsonl_fp);
                write_json_escaped(ctx->jsonl_fp, veh_type);
                fprintf(ctx->jsonl_fp, ",\"bbox\":[%.1f,%.1f,%.1f,%.1f]}",
                        obj_meta->rect_params.left, obj_meta->rect_params.top,
                        obj_meta->rect_params.left + obj_meta->rect_params.width,
                        obj_meta->rect_params.top  + obj_meta->rect_params.height);
            }
            frame_objs++;
        }

        if (ctx->jsonl_fp) {
            fprintf(ctx->jsonl_fp,
                    "],\"counts\":{\"vehicle\":%u,\"person\":%u,\"classified\":%u}}\n",
                    vehicle_count, person_count, classified_count);
        }

        // Top-left live HUD text banner (track + SGIE count sathe!)
        NvDsDisplayMeta *disp = nvds_acquire_display_meta_from_pool(batch_meta);
        NvOSD_TextParams *txt = &disp->text_params[0];
        disp->num_labels = 1;
        txt->display_text = g_malloc0(MAX_HUD_TEXT_LEN);
        snprintf(txt->display_text, MAX_HUD_TEXT_LEN,
                 "Lesson 02 | Frame %u | Vehicles: %u (Classified: %u) | Persons: %u",
                 frame_meta->frame_num, vehicle_count, classified_count, person_count);
        txt->x_offset = 16;
        txt->y_offset = 16;
        txt->font_params.font_name = "Serif";
        txt->font_params.font_size = 16;
        txt->font_params.font_color = (NvOSD_ColorParams){1.0, 1.0, 1.0, 1.0};
        txt->set_bg_clr = 1;
        txt->text_bg_clr = (NvOSD_ColorParams){0.0, 0.0, 0.0, 0.75};
        nvds_add_display_meta_to_frame(frame_meta, disp);

        if (ctx->frame_number % 100 == 0) {
            g_print("[Lesson 02] Frame %4u | objs=%2u | V=%u (SGIE=%u) P=%u\n",
                    frame_meta->frame_num, frame_objs, vehicle_count, classified_count, person_count);
        }
        ctx->frame_number++;
        ctx->total_objects += frame_objs;
    }
    return GST_PAD_PROBE_OK;
}

// Bus callback: EOS (normal finish) ane ERROR handle kare 6
static gboolean
bus_call(GstBus *bus, GstMessage *msg, gpointer data)
{
    (void)bus;
    GMainLoop *loop = (GMainLoop *)data;
    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_EOS:
            g_print("[BUS] EOS reached — MP4 finalized.\n");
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
    if (argc != 7) {
        g_printerr("Usage: %s <input.h264> <pgie.txt> <sgie1_make.txt> <sgie2_type.txt> <out.mp4> <out.jsonl>\n",
                   argv[0]);
        return EXIT_FAILURE;
    }

    AppContext ctx = {0};
    ctx.jsonl_fp = fopen(argv[6], "w");
    if (!ctx.jsonl_fp) { perror("open jsonl"); return EXIT_FAILURE; }

    gst_init(&argc, &argv);
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);

    // 1. Elements banavo — Lesson 01 + 3 nava elements (tracker, sgie1, sgie2)!
    GstElement *pipeline   = gst_pipeline_new("lesson02-test2-pipeline");
    GstElement *source     = gst_element_factory_make("filesrc",        "file-source");
    GstElement *parser_in  = gst_element_factory_make("h264parse",      "h264-parser-in");
    GstElement *decoder    = gst_element_factory_make("nvv4l2decoder",  "nv-decoder");
    GstElement *streammux  = gst_element_factory_make("nvstreammux",    "stream-muxer");
    GstElement *pgie       = gst_element_factory_make("nvinfer",        "primary-detector");
    GstElement *tracker    = gst_element_factory_make("nvtracker",      "object-tracker");   // NAVU: tracking ID
    GstElement *sgie1      = gst_element_factory_make("nvinfer",        "sgie-vehiclemake"); // NAVU: car make
    GstElement *sgie2      = gst_element_factory_make("nvinfer",        "sgie-vehicletype"); // NAVU: car type
    GstElement *conv1      = gst_element_factory_make("nvvideoconvert", "conv-pre-osd");
    GstElement *nvosd      = gst_element_factory_make("nvdsosd",        "nv-osd");
    GstElement *conv2      = gst_element_factory_make("nvvideoconvert", "conv-pre-enc");
    GstElement *enc_caps   = gst_element_factory_make("capsfilter",     "enc-nv12-caps");
    GstElement *encoder    = gst_element_factory_make("nvv4l2h264enc",  "nv-h264-enc");
    GstElement *parser_out = gst_element_factory_make("h264parse",      "h264-parser-out");
    GstElement *muxer      = gst_element_factory_make("qtmux",          "mp4-muxer");
    GstElement *sink       = gst_element_factory_make("filesink",       "file-sink");

    if (!pipeline || !source || !parser_in || !decoder || !streammux || !pgie ||
        !tracker || !sgie1 || !sgie2 || !conv1 || !nvosd || !conv2 ||
        !enc_caps || !encoder || !parser_out || !muxer || !sink)
    {
        g_printerr("[FATAL] Element creation failed.\n");
        fclose(ctx.jsonl_fp);
        return EXIT_FAILURE;
    }

    // 2. Properties set karo
    g_object_set(G_OBJECT(source), "location", argv[1], NULL);
    g_object_set(G_OBJECT(streammux),
                 "batch-size", 1, "width", MUXER_WIDTH, "height", MUXER_HEIGHT,
                 "batched-push-timeout", MUXER_BATCH_TIMEOUT, NULL);
    g_object_set(G_OBJECT(pgie),  "config-file-path", argv[2], NULL);
    g_object_set(G_OBJECT(sgie1), "config-file-path", argv[3], NULL); // unique-id=2 (make)
    g_object_set(G_OBJECT(sgie2), "config-file-path", argv[4], NULL); // unique-id=3 (type)

    // Tracker configuration: NvDCF low-level library + config file (640x384 fast size for GTX 1650)
    g_object_set(G_OBJECT(tracker),
                 "tracker-width",  640,
                 "tracker-height", 384,
                 "gpu-id",         0,
                 "ll-lib-file",    TRACKER_LL_LIB,
                 "ll-config-file", TRACKER_LL_CFG,
                 "display-tracking-id", 1, // Box upar tracking ID number show karo (eg. "car 7")
                 NULL);

    GstCaps *caps = gst_caps_from_string("video/x-raw(memory:NVMM),format=NV12");
    g_object_set(G_OBJECT(enc_caps), "caps", caps, NULL);
    gst_caps_unref(caps);
    g_object_set(G_OBJECT(encoder), "bitrate", 3000000, NULL);
    g_object_set(G_OBJECT(sink), "location", argv[5], "sync", FALSE, NULL);

    // 3. Bus + Bin + Link
    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    guint bus_watch_id = gst_bus_add_watch(bus, bus_call, loop);
    gst_object_unref(bus);

    gst_bin_add_many(GST_BIN(pipeline),
                     source, parser_in, decoder, streammux, pgie, tracker, sgie1, sgie2,
                     conv1, nvosd, conv2, enc_caps, encoder, parser_out, muxer, sink, NULL);

    if (!gst_element_link_many(source, parser_in, decoder, NULL)) {
        g_printerr("[FATAL] Upstream link failed.\n"); return EXIT_FAILURE;
    }
    GstPad *mux_sink = gst_element_request_pad_simple(streammux, "sink_0");
    GstPad *dec_src  = gst_element_get_static_pad(decoder, "src");
    if (!mux_sink || !dec_src || gst_pad_link(dec_src, mux_sink) != GST_PAD_LINK_OK) {
        g_printerr("[FATAL] streammux request pad link failed.\n"); return EXIT_FAILURE;
    }
    gst_object_unref(mux_sink);
    gst_object_unref(dec_src);

    // Dhyaan: order important 6 -> PGIE -> TRACKER -> SGIE1 -> SGIE2 -> OSD!
    if (!gst_element_link_many(streammux, pgie, tracker, sgie1, sgie2,
                               conv1, nvosd, conv2, enc_caps, encoder, parser_out, muxer, sink, NULL))
    {
        g_printerr("[FATAL] Downstream link failed.\n"); return EXIT_FAILURE;
    }

    // 4. Probe lagavo nvdsosd sink pad par
    GstPad *osd_pad = gst_element_get_static_pad(nvosd, "sink");
    gst_pad_add_probe(osd_pad, GST_PAD_PROBE_TYPE_BUFFER, osd_sink_pad_buffer_probe, &ctx, NULL);
    gst_object_unref(osd_pad);

    // 5. Run pipeline + cleanup
    g_print("=== Lesson 02: Starting deepstream-test2 (Tracker + SGIE) ===\n");
    if (gst_element_set_state(pipeline, GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE) {
        g_printerr("[FATAL] PLAYING transition failed.\n"); return EXIT_FAILURE;
    }
    g_main_loop_run(loop);

    gst_element_set_state(pipeline, GST_STATE_NULL);
    gst_object_unref(GST_OBJECT(pipeline));
    g_source_remove(bus_watch_id);
    g_main_loop_unref(loop);
    fclose(ctx.jsonl_fp);

    g_print("=== Finished: %lu frames, %lu detections ===\n",
            (unsigned long)ctx.frame_number, (unsigned long)ctx.total_objects);
    return EXIT_SUCCESS;
}
