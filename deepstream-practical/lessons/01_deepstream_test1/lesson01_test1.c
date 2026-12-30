/*
 * Lesson 01: deepstream-test1 (Headless, Simple Gujarati + English Line-by-Line Edition)
 * -------------------------------------------------------------------------------------
 * Aa C program NVIDIA na official `deepstream-test1` app upar thi banavelo 6.
 * Aa program video ma car, person, bicycle, road_sign detect kare 6 ane MP4 + JSONL save kare 6.
 *
 * Aakhi pipeline (GPU zero-copy memory:NVMM):
 *   [filesrc] -> [h264parse] -> [nvv4l2decoder] -(src)-->(sink_0) [nvstreammux]
 *      -> [nvinfer (PGIE)] -> [nvvideoconvert] -> [nvdsosd]
 *      -> [nvvideoconvert] -> [capsfilter: NVMM/NV12]
 *      -> [nvv4l2h264enc] -> [h264parse] -> [qtmux] -> [filesink]
 *
 * Run karva ni reet:
 *   ./lesson01_test1 <input.h264> <pgie_config.txt> <output.mp4> <detections.jsonl>
 */

#include <gst/gst.h>          // GStreamer na main pipeline functions mate
#include <glib.h>             // GLib loop, types (guint, gchar) ane memory helper mate
#include <stdio.h>            // File read/write (fopen, fprintf, fclose) ane printf mate
#include <stdlib.h>           // EXIT_SUCCESS / EXIT_FAILURE jeva constants mate
#include <string.h>           // String functions mate
#include <cuda_runtime_api.h> // NVIDIA CUDA runtime headers mate (GPU pipeline)
#include "gstnvdsmeta.h"      // DeepStream metadata structs (NvDsBatchMeta, NvDsFrameMeta, NvDsObjectMeta) mate

#define MAX_HUD_TEXT_LEN      128    // Upar left side na HUD text ni max lambai (128 chars)
#define MUXER_OUTPUT_WIDTH    1280   // nvstreammux output frame ni width (720p)
#define MUXER_OUTPUT_HEIGHT   720    // nvstreammux output frame ni height (720p)
#define MUXER_BATCH_TIMEOUT   40000  // Batch push karva ni wait time (40,000 microseconds = 40ms)

// TrafficCamNet model na 4 class IDs (labels.txt pramane)
#define CLASS_VEHICLE         0  // 0 = car / Vehicle
#define CLASS_TWOWHEELER      1  // 1 = bicycle / TwoWheeler
#define CLASS_PERSON          2  // 2 = person / Person
#define CLASS_ROADSIGN        3  // 3 = road_sign / Roadsign

// Aa struct badho shared data (frame count, total objects, JSONL file pointer) ek jagya e rakhe 6.
// Global variable vaparva karta aa struct callback ma pass karvu clean ane safe 6 (senior habit).
typedef struct {
    guint64 frame_number;   // Ketla frames process thai gaya eno counter
    guint64 total_objects;  // Badha frames maline ketla objects malya eno total
    FILE   *jsonl_fp;       // JSONL output file no pointer (data lakhva mate)
} AppContext;

// Aa function JSON ma quote (") ke backslash (\) aave to ene escape kare 6.
// Kem lakhi? Nahitar label ma special char aave to JSON file tuti (invalid) jai sake.
static void
write_json_escaped(FILE *fp, const char *s)
{
    fputc('"', fp);  // Starting double quote lakhvu
    if (s) {         // Jo string NULL naa hoy to j loop chalavvi
        for (const char *p = s; *p; p++) {            // Ek-ek character upar loop
            if (*p == '"' || *p == '\\') fputc('\\', fp); // Quote/backslash pehla "\" muko
            if ((unsigned char)*p >= 0x20) fputc(*p, fp); // Control char skip karine normal char lakho
        }
    }
    fputc('"', fp);  // Closing double quote lakhvu
}

/*
 * osd_sink_pad_buffer_probe
 * -------------------------
 * Aa function ek "toll naka" (checkpoint) 6 je `nvdsosd` element ni entry par lagavelo 6.
 * Darek video frame AI (`nvinfer`) mathi nikli ne jya box dhorva (`nvdsosd`) jay,
 * e pehla aa function call thay 6.
 *
 * Ahi 2 main kaam thay 6:
 *   1) Badha detected objects (car/person/bicycle/conf/bbox) `detections_test1.jsonl` ma lakhe 6.
 *   2) Frame upar left side black patti ma live count (`NvDsDisplayMeta`) add kare 6.
 *
 * Rule: Aa function ma slow kaam (HTTP API call, heavy OpenCV) kadi naa karvu,
 * nahitar aakhi video pipeline dhimi thai jase!
 */
static GstPadProbeReturn
osd_sink_pad_buffer_probe(GstPad *pad, GstPadProbeInfo *info, gpointer u_data)
{
    (void)pad;  // `pad` variable vaparta nathi — compiler warning naa aave etle aa line lakhi 6
    AppContext *ctx = (AppContext *)u_data;  // main() mathi moklelo AppContext struct pacho lidho
    GstBuffer  *buf = GST_PAD_PROBE_INFO_BUFFER(info);  // Pipeline ma thi aavelu current frame buffer lidhu
    if (!buf) {
        return GST_PAD_PROBE_OK;  // Jo buffer khali (NULL) hoy to crash naa thay etle skip kari do
    }

    // Buffer sathe jodayelu DeepStream nu main metadata dabbo (`NvDsBatchMeta`) nikalyu
    NvDsBatchMeta *batch_meta = gst_buffer_get_nvds_batch_meta(buf);
    if (!batch_meta) {
        return GST_PAD_PROBE_OK;  // Metadata naa hoy (eg. empty frame) to crash bachavva skip karo
    }

    // Batch (thaali) ma je jetli frames 6 e badhi upar loop (apde batch-size=1 6 etle 1 frame aavse)
    for (NvDsMetaList *l_frame = batch_meta->frame_meta_list;
         l_frame != NULL;
         l_frame = l_frame->next)
    {
        NvDsFrameMeta *frame_meta = (NvDsFrameMeta *)(l_frame->data); // Ek single frame nu metadata
        guint vehicle_count = 0, twowheeler_count = 0;  // Aa frame na car/bicycle counter 0 thi start
        guint person_count = 0, roadsign_count = 0;     // Aa frame na person/sign counter 0 thi start
        guint frame_objs = 0;                           // Aa frame ma total ketla objects malya

        // JSONL ma aa frame no object start lakho: {"frame":0,"source_id":0,"objects":[
        if (ctx->jsonl_fp) {
            fprintf(ctx->jsonl_fp,
                    "{\"frame\":%u,\"source_id\":%u,\"objects\":[",
                    frame_meta->frame_num, frame_meta->source_id);
        }

        // Have aa ek frame ni andar AI e shodelu ek-ek object upar loop
        for (NvDsMetaList *l_obj = frame_meta->obj_meta_list;
             l_obj != NULL;
             l_obj = l_obj->next)
        {
            NvDsObjectMeta *obj_meta = (NvDsObjectMeta *)(l_obj->data); // Ek object (car/person) ni info

            // class_id joi ne sacha counter ma +1 karo
            switch (obj_meta->class_id) {
                case CLASS_VEHICLE:    vehicle_count++;    break; // Gaadi mali
                case CLASS_TWOWHEELER: twowheeler_count++; break; // Bicycle mali
                case CLASS_PERSON:     person_count++;     break; // Maanas malyo
                case CLASS_ROADSIGN:   roadsign_count++;   break; // Road sign malyu
                default: break;
            }

            // Aa object nu data JSON format ma file ma lakho
            if (ctx->jsonl_fp) {
                if (frame_objs > 0) fputc(',', ctx->jsonl_fp); // Pehla object pachi comma (,) muko

                // Hardcoded naam naa badle model na labels.txt mathi aavelu real naam vapro
                const char *lbl = (obj_meta->obj_label[0] != '\0')
                                  ? obj_meta->obj_label : "unknown";

                fprintf(ctx->jsonl_fp, "{\"class_id\":%d,\"label\":", obj_meta->class_id); // Class ID
                write_json_escaped(ctx->jsonl_fp, lbl); // Safe JSON string label (eg. "car")
                // Confidence + bounding box [x1, y1, x2, y2] (left, top, left+width, top+height)
                fprintf(ctx->jsonl_fp,
                        ",\"conf\":%.4f,\"bbox\":[%.1f,%.1f,%.1f,%.1f]}",
                        obj_meta->confidence,
                        obj_meta->rect_params.left,
                        obj_meta->rect_params.top,
                        obj_meta->rect_params.left + obj_meta->rect_params.width,
                        obj_meta->rect_params.top  + obj_meta->rect_params.height);
            }
            frame_objs++; // Aa frame no object count +1
        }

        // JSONL ma frame ni end ane class totals lakho (newline `\n` = 1 frame per line)
        if (ctx->jsonl_fp) {
            fprintf(ctx->jsonl_fp,
                    "],\"counts\":{\"vehicle\":%u,\"twowheeler\":%u,\"person\":%u,\"roadsign\":%u}}\n",
                    vehicle_count, twowheeler_count, person_count, roadsign_count);
        }

        // Have frame upar left side text patti (HUD) dhorva mate DisplayMeta pool mathi dabbo lo
        NvDsDisplayMeta *display_meta = nvds_acquire_display_meta_from_pool(batch_meta);
        NvOSD_TextParams *txt = &display_meta->text_params[0]; // Pehla text label nu slot
        display_meta->num_labels = 1;                          // Apde 1 j text line dhorvi 6

        // Text store karva memory allocate karo (DeepStream OSD pachi ene use/release kare 6)
        txt->display_text = g_malloc0(MAX_HUD_TEXT_LEN);
        // Actual HUD text banavo: "Frame 200 | Person: 7  Vehicle: 20 ..."
        snprintf(txt->display_text, MAX_HUD_TEXT_LEN,
                 "Frame %u | Person: %u  Vehicle: %u  TwoWheeler: %u  RoadSign: %u",
                 frame_meta->frame_num, person_count, vehicle_count,
                 twowheeler_count, roadsign_count);

        txt->x_offset = 16;   // Left side thi 16 px dur
        txt->y_offset = 16;   // Upar thi 16 px niche
        txt->font_params.font_name = "Serif";  // Font nu naam
        txt->font_params.font_size = 16;       // Akshar ni size
        txt->font_params.font_color = (NvOSD_ColorParams){1.0, 1.0, 1.0, 1.0}; // Safed color (RGBA)
        txt->set_bg_clr = 1;  // Text ni pachal background patti ON (1=yes)
        txt->text_bg_clr = (NvOSD_ColorParams){0.0, 0.0, 0.0, 0.75}; // Kali patti, 75% opaque

        // Banavelu text frame sathe jodi do — aagad `nvdsosd` ene GPU par video upar dhori dese
        nvds_add_display_meta_to_frame(frame_meta, display_meta);

        // Log bharai naa jay etle darek 100mi frame par j screen par status print karo
        if (ctx->frame_number % 100 == 0) {
            g_print("[Lesson 01] Frame %4u | objs=%2u | P=%u V=%u 2W=%u RS=%u\n",
                    frame_meta->frame_num, frame_objs,
                    person_count, vehicle_count, twowheeler_count, roadsign_count);
        }

        ctx->frame_number++;           // Total frames counter +1
        ctx->total_objects += frame_objs; // Total detections counter update
    }

    return GST_PAD_PROBE_OK; // Frame ne pipeline ma aagad java do (DROP naa karo)
}

/*
 * bus_call
 * --------
 * GStreamer pipeline na messages (EOS = puro thayo, WARNING, ERROR) ahi aave 6.
 * Kem lakhi? Video khatam thay tyare loop band karva ane error aave to exact kaaran print karva.
 */
static gboolean
bus_call(GstBus *bus, GstMessage *msg, gpointer data)
{
    (void)bus;                          // Unused parameter warning rokva mate
    GMainLoop *loop = (GMainLoop *)data; // main() nu event loop pachu lidhu

    switch (GST_MESSAGE_TYPE(msg)) {
        case GST_MESSAGE_EOS:
            // Video puro thayo ane qtmux e MP4 nu index (`moov`) lakhi didhu -> loop band karo
            g_print("[BUS] End of stream (EOS) — MP4 header finalized cleanly.\n");
            g_main_loop_quit(loop);
            break;
        case GST_MESSAGE_WARNING: {
            // Non-fatal warning print karo (pipeline chaltu rahese)
            gchar *debug = NULL;
            GError *err = NULL;
            gst_message_parse_warning(msg, &err, &debug);
            g_printerr("[BUS WARNING] %s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
            g_free(debug);
            g_error_free(err);
            break;
        }
        case GST_MESSAGE_ERROR: {
            // Fatal error aave to element nu naam + debug details print karine loop band karo
            gchar *debug = NULL;
            GError *err = NULL;
            gst_message_parse_error(msg, &err, &debug);
            g_printerr("[BUS ERROR] %s: %s\n", GST_OBJECT_NAME(msg->src), err->message);
            if (debug) g_printerr("  Debug details: %s\n", debug);
            g_free(debug);
            g_error_free(err);
            g_main_loop_quit(loop);
            break;
        }
        default:
            break;
    }
    return TRUE; // TRUE return karo etle bus watch chalu rahe
}

int
main(int argc, char *argv[])
{
    // Command line par exact 4 arguments (input, pgie config, output mp4, jsonl) joiye
    if (argc != 5) {
        g_printerr("Usage: %s <input.h264> <pgie_config.txt> <output.mp4> <detections.jsonl>\n",
                   argv[0]);
        return EXIT_FAILURE;
    }

    const char *input_h264 = argv[1]; // Input raw H.264 video file no path
    const char *pgie_cfg   = argv[2]; // Detector model config (`pgie_config.txt`)
    const char *out_mp4    = argv[3]; // Output annotated MP4 file path
    const char *out_jsonl  = argv[4]; // Output JSONL detection log file path

    // Shared context 0 thi initialize karo ane JSONL file write mode ma kholo
    AppContext ctx = {0};
    ctx.jsonl_fp = fopen(out_jsonl, "w");
    if (!ctx.jsonl_fp) {
        perror("Failed to open JSONL output");
        return EXIT_FAILURE;
    }

    gst_init(&argc, &argv);               // GStreamer library start karo (badha plugins load thay)
    GMainLoop *loop = g_main_loop_new(NULL, FALSE); // Event loop banavo je EOS/error sudhi wait karse

    /* 1. Badha GStreamer ane DeepStream elements (factory na machines) banavo */
    GstElement *pipeline   = gst_pipeline_new("lesson01-test1-pipeline"); // Main container
    GstElement *source     = gst_element_factory_make("filesrc",        "file-source");       // Disk mathi file read kare
    GstElement *h264parser = gst_element_factory_make("h264parse",      "h264-parser-in");    // H.264 stream parse kare
    GstElement *decoder    = gst_element_factory_make("nvv4l2decoder",  "nv-decoder");        // GPU par video decode kare (NVMM)
    GstElement *streammux  = gst_element_factory_make("nvstreammux",    "stream-muxer");      // Frame ni batch (thaali) banave
    GstElement *pgie       = gst_element_factory_make("nvinfer",        "primary-detector");  // TensorRT AI detection chalave
    GstElement *nvvidconv1 = gst_element_factory_make("nvvideoconvert", "nvvidconv-pre-osd"); // NV12 -> RGBA convert (OSD mate)
    GstElement *nvosd      = gst_element_factory_make("nvdsosd",        "nv-osd");            // GPU par box + HUD text dhore
    GstElement *nvvidconv2 = gst_element_factory_make("nvvideoconvert", "nvvidconv-pre-enc"); // RGBA -> NV12 convert (encoder mate)
    GstElement *enc_caps   = gst_element_factory_make("capsfilter",     "enc-nv12-caps");     // Format fix kare: GPU NVMM + NV12
    GstElement *encoder    = gst_element_factory_make("nvv4l2h264enc",  "nv-h264-encoder");   // GPU NVENC thi H.264 encode kare
    GstElement *out_parser = gst_element_factory_make("h264parse",      "h264-parser-out");   // Encoded H.264 stream goothve
    GstElement *muxer      = gst_element_factory_make("qtmux",          "mp4-muxer");         // H.264 ne MP4 dabba ma pack kare
    GstElement *sink       = gst_element_factory_make("filesink",       "file-sink");         // Final MP4 disk par save kare

    // Koi pan element NULL aavyo (eg. plugin missing hoy) to tarat error print karine band thay jao
    if (!pipeline || !source || !h264parser || !decoder || !streammux || !pgie ||
        !nvvidconv1 || !nvosd || !nvvidconv2 || !enc_caps || !encoder ||
        !out_parser || !muxer || !sink)
    {
        g_printerr("[FATAL] Failed to create one or more GStreamer elements.\n");
        fclose(ctx.jsonl_fp);
        return EXIT_FAILURE;
    }

    /* 2. Darek element ni settings (properties) set karo */
    g_object_set(G_OBJECT(source), "location", input_h264, NULL); // Kaya file mathi video vanchvo

    g_object_set(G_OBJECT(streammux),
                 "batch-size",           1,                   // 1 camera/file 6 etle batch=1
                 "width",                MUXER_OUTPUT_WIDTH,  // Output width 1280
                 "height",               MUXER_OUTPUT_HEIGHT, // Output height 720
                 "batched-push-timeout", MUXER_BATCH_TIMEOUT, // 40ms wait karine batch aagad moklo
                 NULL);

    g_object_set(G_OBJECT(pgie), "config-file-path", pgie_cfg, NULL); // AI model config path

    // Encoder ne strict GPU memory (NVMM) ane NV12 format j aape e mate capsfilter
    GstCaps *caps = gst_caps_from_string("video/x-raw(memory:NVMM),format=NV12");
    g_object_set(G_OBJECT(enc_caps), "caps", caps, NULL);
    gst_caps_unref(caps); // Temporary caps object free karo (memory leak naa thay)

    g_object_set(G_OBJECT(encoder), "bitrate", 3000000, NULL); // Video quality: 3 Mbps
    g_object_set(G_OBJECT(sink), "location", out_mp4, "sync", FALSE, NULL); // sync=FALSE -> jetli fast thay etli fast save karo

    /* 3. Pipeline na messages sunva mate bus_call callback jodo */
    GstBus *bus = gst_pipeline_get_bus(GST_PIPELINE(pipeline));
    guint bus_watch_id = gst_bus_add_watch(bus, bus_call, loop);
    gst_object_unref(bus);

    /* 4. Badha elements ne main pipeline bin ni andar muki do */
    gst_bin_add_many(GST_BIN(pipeline),
                     source, h264parser, decoder, streammux, pgie,
                     nvvidconv1, nvosd, nvvidconv2, enc_caps, encoder,
                     out_parser, muxer, sink, NULL);

    /* 5a. Static pad vadu pehlu jodhan: source -> h264parser -> decoder */
    if (!gst_element_link_many(source, h264parser, decoder, NULL)) {
        g_printerr("[FATAL] Could not link source -> h264parser -> decoder.\n");
        return EXIT_FAILURE;
    }

    /* 5b. IMPORTANT: nvstreammux ma multiple camera aavi sake 6, etle enu input pad
     *     static nathi — apde `sink_0` pad request karine decoder sathe jodvu pade 6. */
    GstPad *mux_sink_pad = gst_element_request_pad_simple(streammux, "sink_0");
    GstPad *dec_src_pad  = gst_element_get_static_pad(decoder, "src");
    if (!mux_sink_pad || !dec_src_pad ||
        gst_pad_link(dec_src_pad, mux_sink_pad) != GST_PAD_LINK_OK)
    {
        g_printerr("[FATAL] Could not link decoder.src -> streammux.sink_0.\n");
        return EXIT_FAILURE;
    }
    gst_object_unref(mux_sink_pad); // Reference count ochho karo (pad pipeline sathe safe 6)
    gst_object_unref(dec_src_pad);

    /* 5c. Baki badha elements ne line-sir jodi do: streammux -> ... -> filesink */
    if (!gst_element_link_many(streammux, pgie, nvvidconv1, nvosd,
                               nvvidconv2, enc_caps, encoder, out_parser,
                               muxer, sink, NULL))
    {
        g_printerr("[FATAL] Could not link downstream pipeline elements.\n");
        return EXIT_FAILURE;
    }

    /* 6. `nvdsosd` na sink pad par apdo toll-naka (buffer probe) lagavo */
    GstPad *osd_sink_pad = gst_element_get_static_pad(nvosd, "sink");
    if (!osd_sink_pad) {
        g_printerr("[FATAL] Unable to get nvdsosd sink pad.\n");
        return EXIT_FAILURE;
    }
    // `&ctx` pass karyu jethi probe function ma frame count ane JSONL file pointer mali rahe
    gst_pad_add_probe(osd_sink_pad, GST_PAD_PROBE_TYPE_BUFFER,
                      osd_sink_pad_buffer_probe, &ctx, NULL);
    gst_object_unref(osd_sink_pad);

    /* 7. Pipeline ne PLAYING state ma muki ne video process chalu karo */
    g_print("=== Lesson 01: Starting deepstream-test1 ===\n");
    g_print("  Input : %s\n", input_h264);
    g_print("  PGIE  : %s\n", pgie_cfg);
    g_print("  MP4   : %s\n", out_mp4);
    g_print("  JSONL : %s\n", out_jsonl);

    GstStateChangeReturn ret = gst_element_set_state(pipeline, GST_STATE_PLAYING);
    if (ret == GST_STATE_CHANGE_FAILURE) {
        g_printerr("[FATAL] Unable to set pipeline to PLAYING state.\n");
        return EXIT_FAILURE;
    }

    g_main_loop_run(loop); // Ahi program atki ne EOS (video end) athva ERROR ni rah jovse

    /* 8. Kaam puru thaya pachi badhi resources clean karine memory free karo */
    gst_element_set_state(pipeline, GST_STATE_NULL); // Pipeline stop karo ane GPU memory chhodo
    gst_object_unref(GST_OBJECT(pipeline));          // Pipeline object delete karo
    g_source_remove(bus_watch_id);                   // Bus watch hatavo
    g_main_loop_unref(loop);                         // Main loop free karo
    fclose(ctx.jsonl_fp);                            // JSONL file flush + close karo (data naa khovay!)

    g_print("=== Finished: processed %lu frames, %lu total detections ===\n",
            (unsigned long)ctx.frame_number, (unsigned long)ctx.total_objects);
    return EXIT_SUCCESS;
}
