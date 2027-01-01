// Single I/O thread (live555 + coroutines) demuxes many RTSP streams;
// a thread pool decodes. H.264 video only, RTP over TCP.
// Usage: ./rtsp_decode rtsp://user:pass@host/path [more URLs...]

#include <BasicUsageEnvironment.hh>
#include <boost/asio.hpp>
#include <liveMedia.hh>

extern "C" {
#include <libavcodec/avcodec.h>
}

import std; // keep after all #includes

namespace asio = boost::asio;

constexpr int kMaxPending = 100;  // queued access units per stream
constexpr unsigned kNalBuffer = 2 * 1024 * 1024;  // largest NAL unit accepted
constexpr int64_t kTimeoutUs = 10'000'000;        // command and stall timeout
constexpr int64_t kKeepAliveUs = 30'000'000;
constexpr uint8_t kStartCode[] = {0, 0, 0, 1};

static std::atomic<bool> g_stop{false};  // set on a pool thread
static EventLoopWatchVariable g_quit;    // needs a recent live555
static int g_active = 0;                 // running coroutines

// How to wake whatever a stream's coroutine is waiting on. I/O thread only.
struct Cancel {
  bool requested = false;
  void (*abort)(void*) = nullptr;
  void* arg = nullptr;
  void fire() {
    if (auto f = std::exchange(abort, nullptr)) f(arg);
  }
};

// ---------------------------------------------------------------- decoding

struct Stream {
  Stream(int id, asio::thread_pool& pool)
      : id(id), strand(asio::make_strand(pool)) {}
  ~Stream() { avcodec_free_context(&dec); }

  const int id;
  asio::strand<asio::thread_pool::executor_type> strand;
  AVCodecContext* dec = nullptr;  // used on the strand once opened
  std::atomic<int> pending{0};
  unsigned long frames = 0;  // strand only

  // I/O thread only
  Cancel cancel;
  std::vector<uint8_t> params;  // SPS/PPS from the SDP (Annex B)
  std::vector<uint8_t> au;      // access unit being assembled (Annex B)
  int64_t au_pts = 0;
  bool au_has_slice = false;
  bool au_has_idr = false;
  bool need_idr = true;

  bool open() {
    const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_H264);
    if (!codec || !(dec = avcodec_alloc_context3(codec))) return false;
    dec->thread_count = 1;  // parallelism comes from the pool
    dec->pkt_timebase = {1, 1'000'000};
    return avcodec_open2(dec, codec, nullptr) == 0;
  }

  void resetAu() {
    au.clear();
    au_has_slice = au_has_idr = false;
  }

  // Hand the assembled access unit to the pool.
  void flush() {
    if (!au_has_slice) return;  // keep SPS/PPS/SEI for the next slice
    if (pending >= kMaxPending) need_idr = true;  // decoder is behind
    if (need_idr && (!au_has_idr || pending >= kMaxPending)) {
      resetAu();
      return;
    }
    need_idr = false;
    // In-band parameter sets come later in the buffer and take precedence.
    if (au_has_idr) au.insert(au.begin(), params.begin(), params.end());

    AVPacket* p = av_packet_alloc();
    if (!p || av_new_packet(p, static_cast<int>(au.size())) < 0) {
      av_packet_free(&p);
      need_idr = true;
      resetAu();
      return;
    }
    std::memcpy(p->data, au.data(), au.size());
    p->pts = au_pts;
    resetAu();

    ++pending;
    asio::post(strand, [this, p] { decode(p); });
  }

  void addNal(const uint8_t* nal, unsigned size, int64_t pts, bool marker) {
    if (size == 0) return;
    if (au_has_slice && pts != au_pts) flush();
    au_pts = pts;
    int type = nal[0] & 0x1f;
    au.insert(au.end(), kStartCode, kStartCode + 4);
    au.insert(au.end(), nal, nal + size);
    if (type >= 1 && type <= 5) au_has_slice = true;
    if (type == 5) au_has_idr = true;
    if (marker) flush();
  }

  void decode(AVPacket* p) {
    if (avcodec_send_packet(dec, p) == 0) {
      AVFrame* f = av_frame_alloc();
      while (f && avcodec_receive_frame(dec, f) == 0) {
        // Your frame processing goes here.
        if (++frames % 100 == 0)
          std::println("[{}] {} frames, {}x{}", id, frames, f->width,
                       f->height);
        av_frame_unref(f);
      }
      av_frame_free(&f);
    }
    av_packet_free(&p);
    --pending;
  }
};

// ---------------------------------------------------------------- coroutines

struct Task {
  struct promise_type {
    Task get_return_object() { return {}; }
    std::suspend_never initial_suspend() { return {}; }
    std::suspend_never final_suspend() noexcept { return {}; }
    void return_void() {}
    void unhandled_exception() { std::terminate(); }
  };
};

struct Reply {
  int code = -1;
  std::string body;
};

class Client : public RTSPClient {
 public:
  Client(UsageEnvironment& env, const char* url)
      : RTSPClient(env, url, 0, "rtsp_decode", 0, -1) {}

  std::coroutine_handle<> waiter;
  Reply reply;
  bool ready = false;

  void complete(int code, std::string body) {
    reply = {code, std::move(body)};
    ready = true;
    if (auto h = std::exchange(waiter, {})) h.resume();
  }

  static void done(RTSPClient* rc, int code, char* result,
                   std::size_t /*cmdId*/, Boolean /*unnamed flag*/) {
    std::string body = result ? result : "";
    delete[] result;
    static_cast<Client*>(rc)->complete(code, std::move(body));
  }
};

// Await the response to one RTSP command.
template <class Send>
struct Command {
  Client& c;
  Cancel& cancel;
  Send send;
  TaskToken timer = nullptr;

  bool await_ready() {
    c.reply = {};
    return cancel.requested;
  }
  bool await_suspend(std::coroutine_handle<> h) {
    c.ready = false;
    send();
    if (c.ready) return false;  // completed synchronously
    c.waiter = h;
    cancel.abort = abort;
    cancel.arg = this;
    timer =
        c.envir().taskScheduler().scheduleDelayedTask(kTimeoutUs, abort, this);
    return true;
  }
  Reply await_resume() {
    cancel.abort = nullptr;
    c.envir().taskScheduler().unscheduleDelayedTask(timer);
    return std::move(c.reply);
  }
  static void abort(void* p) {
    static_cast<Command*>(p)->c.complete(-1, "cancelled or timed out");
  }
};

template <class Send>
Command<Send> command(Client& c, Cancel& cancel, Send send) {
  return {c, cancel, std::move(send)};
}

struct Frame {
  bool ok = false;
  unsigned size = 0;
  bool truncated = false;
  int64_t pts = 0;
};

// Await one NAL unit. ok is false on closure, stall or cancellation.
struct NextFrame {
  TaskScheduler& sched;
  Cancel& cancel;
  FramedSource& src;
  std::vector<uint8_t>& buf;

  Frame frame{};
  std::coroutine_handle<> waiter{};
  TaskToken timer = nullptr;
  bool starting = false;
  bool finished = false;

  bool await_ready() { return cancel.requested; }
  bool await_suspend(std::coroutine_handle<> h) {
    waiter = h;
    starting = true;
    src.getNextFrame(buf.data(), static_cast<unsigned>(buf.size()), after, this,
                     closed, this);
    starting = false;
    if (finished) return false;  // delivered synchronously
    cancel.abort = abort;
    cancel.arg = this;
    timer = sched.scheduleDelayedTask(kTimeoutUs, abort, this);
    return true;
  }
  Frame await_resume() { return frame; }

  void finish() {
    finished = true;
    cancel.abort = nullptr;
    sched.unscheduleDelayedTask(timer);
    if (!starting) waiter.resume();  // do not touch *this afterwards
  }
  static void after(void* p, unsigned size, unsigned truncated,
                    struct timeval tv, unsigned) {
    auto* self = static_cast<NextFrame*>(p);
    self->frame = {true, size, truncated != 0,
                   int64_t(tv.tv_sec) * 1'000'000 + tv.tv_usec};
    self->finish();
  }
  static void closed(void* p) { static_cast<NextFrame*>(p)->finish(); }
  static void abort(void* p) {
    auto* self = static_cast<NextFrame*>(p);
    self->src.stopGettingFrames();
    self->finish();
  }
};

struct Sleep {
  TaskScheduler& sched;
  Cancel& cancel;
  int64_t us;
  std::coroutine_handle<> waiter{};
  TaskToken timer = nullptr;

  bool await_ready() { return cancel.requested; }
  void await_suspend(std::coroutine_handle<> h) {
    waiter = h;
    cancel.abort = wake;
    cancel.arg = this;
    timer = sched.scheduleDelayedTask(us, wake, this);
  }
  void await_resume() {}
  static void wake(void* p) {
    auto* self = static_cast<Sleep*>(p);
    self->cancel.abort = nullptr;
    self->sched.unscheduleDelayedTask(self->timer);
    self->waiter.resume();
  }
};

// ---------------------------------------------------------------- session

// Owns the live555 objects of one connection attempt.
struct Session {
  Client* client = nullptr;
  MediaSession* media = nullptr;
  MediaSubsession* sub = nullptr;
  TaskToken keepalive = nullptr;
  bool set_up = false;

  ~Session() {
    client->envir().taskScheduler().unscheduleDelayedTask(keepalive);
    if (sub && sub->rtcpInstance())
      sub->rtcpInstance()->setByeHandler(nullptr, nullptr);
    if (set_up) client->sendTeardownCommand(*media, nullptr);
    Medium::close(media);
    Medium::close(client);
  }

  static void ping(void* p) {
    auto* s = static_cast<Session*>(p);
    s->client->sendGetParameterCommand(*s->media, nullptr, "");
    s->keepalive = s->client->envir().taskScheduler().scheduleDelayedTask(
        kKeepAliveUs, ping, s);
  }
};

static void onBye(void* p) { static_cast<Cancel*>(p)->fire(); }

static std::vector<uint8_t> parameterSets(MediaSubsession& sub) {
  std::vector<uint8_t> out;
  unsigned count = 0;
  SPropRecord* records =
      parseSPropParameterSets(sub.fmtp_spropparametersets(), count);
  for (unsigned i = 0; i < count; ++i) {
    out.insert(out.end(), kStartCode, kStartCode + 4);
    out.insert(out.end(), records[i].sPropBytes,
               records[i].sPropBytes + records[i].sPropLength);
  }
  delete[] records;
  return out;
}

static MediaSubsession* findH264(MediaSession& media) {
  MediaSubsessionIterator it(media);
  while (MediaSubsession* sub = it.next()) {
    if (std::strcmp(sub->mediumName(), "video") == 0 &&
        std::strcmp(sub->codecName(), "H264") == 0)
      return sub;
  }
  return nullptr;
}

// One coroutine per stream: connect, receive, and reconnect with backoff.
static Task run(UsageEnvironment& env, std::string url, Stream& s) {
  ++g_active;
  TaskScheduler& sched = env.taskScheduler();
  Cancel& cancel = s.cancel;
  std::vector<uint8_t> buf(kNalBuffer);
  int64_t backoff = 1'000'000;

  auto report = [&](const char* what) {
    if (!cancel.requested)
      std::println(std::cerr, "[{}] {}: {}", s.id, what, env.getResultMsg());
  };

  while (!cancel.requested) {
    {
      Session ses;
      ses.client = new Client(env, url.c_str());
      Client& c = *ses.client;
      s.resetAu();
      s.need_idr = true;

      Reply r = co_await command(c, cancel,
                                 [&] { c.sendDescribeCommand(Client::done); });
      if (r.code == 0) ses.media = MediaSession::createNew(env, r.body.c_str());
      if (ses.media) ses.sub = findH264(*ses.media);

      if (!ses.sub || !ses.sub->initiate()) {
        report("DESCRIBE failed or no usable H.264 track");
      } else {
        s.params = parameterSets(*ses.sub);
        r = co_await command(c, cancel, [&] {
          c.sendSetupCommand(*ses.sub, Client::done, False, True);
        });
        ses.set_up = r.code == 0;
        if (ses.set_up)
          r = co_await command(
              c, cancel, [&] { c.sendPlayCommand(*ses.media, Client::done); });

        if (r.code != 0) {
          report("SETUP or PLAY failed");
        } else {
          if (ses.sub->rtcpInstance())
            ses.sub->rtcpInstance()->setByeHandler(onBye, &cancel);
          ses.keepalive =
              sched.scheduleDelayedTask(kKeepAliveUs, Session::ping, &ses);

          for (;;) {
            Frame f =
                co_await NextFrame{sched, cancel, *ses.sub->readSource(), buf};
            if (!f.ok) break;
            backoff = 1'000'000;
            if (f.truncated) {
              s.resetAu();
              s.need_idr = true;
              continue;
            }
            RTPSource* rtp = ses.sub->rtpSource();
            s.addNal(buf.data(), f.size, f.pts,
                     rtp && rtp->curPacketMarkerBit());
          }
          report("stream ended or stalled");
        }
      }
    }  // Session closes here

    co_await Sleep{sched, cancel, backoff};
    backoff = std::min<int64_t>(backoff * 2, 30'000'000);
  }

  if (--g_active == 0) g_quit = 1;
}

// ---------------------------------------------------------------- main

using Streams = std::vector<std::unique_ptr<Stream>>;

struct Watcher {
  TaskScheduler& sched;
  Streams& streams;

  // Turns a signal into cancellation on the I/O thread.
  static void tick(void* p) {
    auto* w = static_cast<Watcher*>(p);
    if (g_stop) {
      for (auto& s : w->streams) {
        s->cancel.requested = true;
        s->cancel.fire();
      }
      return;
    }
    w->sched.scheduleDelayedTask(100'000, tick, w);
  }
};

int main(int argc, char** argv) {
  if (argc < 2) {
    std::println(std::cerr, "usage: {} rtsp://... [rtsp://...]", argv[0]);
    return 1;
  }
  asio::thread_pool pool(std::max(1u, std::thread::hardware_concurrency()));
  asio::signal_set signals(pool, SIGINT, SIGTERM);
  signals.async_wait([](const boost::system::error_code& ec, int) {
    if (!ec) g_stop = true;
  });
  TaskScheduler* scheduler = BasicTaskScheduler::createNew();
  UsageEnvironment* env = BasicUsageEnvironment::createNew(*scheduler);

  Streams streams;
  for (int i = 1; i < argc; ++i) {
    streams.push_back(std::make_unique<Stream>(i - 1, pool));
    if (!streams.back()->open()) {
      std::println(std::cerr, "cannot open decoder");
      return 1;
    }
  }
  for (int i = 1; i < argc; ++i) run(*env, argv[i], *streams[i - 1]);

  Watcher watcher{*scheduler, streams};
  Watcher::tick(&watcher);
  scheduler->doEventLoop(&g_quit);  // returns once every coroutine has exited

  signals.cancel();  // otherwise the pending wait can keep join() blocked
  pool.join();       // drain decoders before destroying streams
  streams.clear();
  env->reclaim();
  delete scheduler;
}