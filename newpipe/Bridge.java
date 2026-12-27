// Waxwing's NewPipe backend: accepts the few yt-dlp style arguments Waxwing sends and
// prints the same JSON lines, using NewPipeExtractor (GPLv3) underneath.
import java.io.*;
import java.net.*;
import java.net.http.*;
import java.util.*;
import com.grack.nanojson.*;
import org.schabi.newpipe.extractor.*;
import org.schabi.newpipe.extractor.downloader.*;
import org.schabi.newpipe.extractor.stream.*;
import org.schabi.newpipe.extractor.playlist.*;
import org.schabi.newpipe.extractor.services.youtube.linkHandler.YoutubeSearchQueryHandlerFactory;

public class Bridge {
    static final String UA = "Mozilla/5.0 (Windows NT 10.0; Win64; x64; rv:140.0) Gecko/20100101 Firefox/140.0";
    static final PrintStream OUT = new PrintStream(new FileOutputStream(FileDescriptor.out), true, java.nio.charset.StandardCharsets.UTF_8);

    static class Http extends Downloader {
        final HttpClient client = HttpClient.newBuilder().followRedirects(HttpClient.Redirect.NORMAL)
                .connectTimeout(java.time.Duration.ofSeconds(15)).build();
        @Override public Response execute(Request r) throws IOException {
            HttpRequest.Builder b = HttpRequest.newBuilder(URI.create(r.url())).timeout(java.time.Duration.ofSeconds(30));
            byte[] data = r.dataToSend();
            b.method(r.httpMethod(), data == null ? HttpRequest.BodyPublishers.noBody() : HttpRequest.BodyPublishers.ofByteArray(data));
            b.setHeader("User-Agent", UA);
            r.headers().forEach((k, vs) -> vs.forEach(v -> {
                try { b.header(k, v); } catch (IllegalArgumentException ignored) { }   // restricted headers
            }));
            try {
                HttpResponse<String> s = client.send(b.build(), HttpResponse.BodyHandlers.ofString());
                return new Response(s.statusCode(), "", s.headers().map(), s.body(), s.uri().toString());
            } catch (InterruptedException e) { throw new IOException(e); }
        }
    }

    static String best(List<Image> images) {
        return images.stream().max(Comparator.comparingInt(Image::getHeight)).map(Image::getUrl).orElse("");
    }

    static void item(InfoItem i, String playlistTitle) throws Exception {
        JsonObject o = new JsonObject();
        if (i instanceof StreamInfoItem) {
            StreamInfoItem s = (StreamInfoItem) i;
            o.put("id", ServiceList.YouTube.getStreamLHFactory().fromUrl(s.getUrl()).getId());
            o.put("title", s.getName());
            o.put("channel", s.getUploaderName());
            o.put("duration", Math.max(0, s.getDuration()));
            if (s.getStreamType() == StreamType.LIVE_STREAM) o.put("live_status", "is_live");
        } else if (i instanceof PlaylistInfoItem) {
            o.put("id", ServiceList.YouTube.getPlaylistLHFactory().fromUrl(i.getUrl()).getId());
            o.put("title", i.getName());
        } else return;
        JsonObject thumb = new JsonObject();
        thumb.put("url", best(i.getThumbnails()));
        JsonArray thumbs = new JsonArray();
        thumbs.add(thumb);
        o.put("thumbnails", thumbs);
        if (playlistTitle != null) o.put("playlist_title", playlistTitle);
        OUT.println(JsonWriter.string(o));
    }

    // prints pages until `limit` items have gone out
    static <T extends InfoItem> void pages(ListExtractor<T> ex, int limit, String title) throws Exception {
        ListExtractor.InfoItemsPage<T> page = ex.getInitialPage();
        int n = 0;
        while (true) {
            for (T i : page.getItems()) {
                if (n >= limit) return;
                item(i, title);
                ++n;
            }
            if (n >= limit || !page.hasNextPage()) return;
            page = ex.getPage(page.getNextPage());
        }
    }

    static void search(String query, String filter, int limit) throws Exception {
        var ex = ServiceList.YouTube.getSearchExtractor(query, List.of(filter), "");
        ex.fetchPage();
        pages(ex, limit, null);
    }

    static void resolve(String url) throws Exception {
        StreamInfo info = StreamInfo.getInfo(ServiceList.YouTube, url);
        AudioStream pick = info.getAudioStreams().stream()
                .filter(a -> a.isUrl() && a.getDeliveryMethod() == DeliveryMethod.PROGRESSIVE_HTTP)
                .max(Comparator.<AudioStream>comparingInt(a -> a.getFormat() == MediaFormat.M4A ? 1 : 0)
                        .thenComparingInt(AudioStream::getAverageBitrate))
                .orElseThrow(() -> new IOException("requested format is not available"));
        JsonObject o = new JsonObject();
        o.put("id", info.getId());
        o.put("title", info.getName());
        o.put("channel", info.getUploaderName());
        o.put("duration", info.getDuration());
        o.put("url", pick.getContent());
        o.put("ext", pick.getFormat() == null ? "" : pick.getFormat().getSuffix());
        o.put("acodec", pick.getCodec() == null ? "" : pick.getCodec());
        o.put("abr", Math.max(0, pick.getAverageBitrate()));
        o.put("view_count", Math.max(0, info.getViewCount()));
        if (info.getUploadDate() != null)
            o.put("upload_date", info.getUploadDate().offsetDateTime().format(java.time.format.DateTimeFormatter.BASIC_ISO_DATE).substring(0, 8));
        o.put("webpage_url", info.getUrl());
        JsonObject headers = new JsonObject();
        headers.put("User-Agent", UA);
        o.put("http_headers", headers);
        OUT.println(JsonWriter.string(o));
    }

    public static void main(String[] args) {
        try {
            NewPipe.init(new Http());
            String target = args[args.length - 1];
            int end = Arrays.asList(args).indexOf("--playlist-end");
            int limit = end >= 0 ? Integer.parseInt(args[end + 1]) : 1000;
            if (target.startsWith("ytsearch")) {
                int colon = target.indexOf(':');
                search(target.substring(colon + 1), YoutubeSearchQueryHandlerFactory.VIDEOS,
                       Integer.parseInt(target.substring(8, colon)));
            } else if (target.contains("/results?")) {
                String q = URLDecoder.decode(target.substring(target.indexOf("search_query=") + 13), "UTF-8");
                search(q, YoutubeSearchQueryHandlerFactory.PLAYLISTS, limit);
            } else if (target.contains("/playlist?")) {
                PlaylistExtractor ex = ServiceList.YouTube.getPlaylistExtractor(target);
                ex.fetchPage();
                pages(ex, limit, ex.getName());
            } else if (target.contains("/watch?")) {
                resolve(target);
            } else {
                throw new IOException("NewPipe can't handle that request");
            }
        } catch (Throwable e) {
            System.err.println("ERROR: " + (e.getMessage() != null ? e.getMessage() : e.toString()));
            System.exit(1);
        }
        System.exit(0);
    }
}
