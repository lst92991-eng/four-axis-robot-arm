// 替换视频源，核对 Camera 类每次调用只读一次、失败恢复以及析构自动释放。
#include <opencv2/videoio.hpp>
#include <iostream>
#include <stdexcept>

namespace mock {
int reads = 0;
int releases = 0;
int queueSize = 0;
cv::Size mode{640, 480};
bool allowOpen = true, dropFrame = false, decoderError = false;
}

namespace cv {
class ScriptedCapture
{
    bool opened = false;
public:
    bool open(const std::string &device, int backend)
    {
        opened = mock::allowOpen && device == "/dev/video11" && backend == CAP_V4L2;
        return opened;
    }
    bool set(int property, double value)
    {
        if (!opened) return false;
        if (property == CAP_PROP_FRAME_WIDTH) mock::mode.width = int(value);
        else if (property == CAP_PROP_FRAME_HEIGHT) mock::mode.height = int(value);
        else if (property == CAP_PROP_BUFFERSIZE) mock::queueSize = int(value);
        return true;
    }
    void release()
    {
        if (opened) ++mock::releases;
        opened = false;
    }
    bool read(Mat &frame)
    {
        ++mock::reads;
        if (!opened || mock::dropFrame) { frame.release(); return false; }
        frame.create(2, 2, CV_8UC1);
        frame.setTo(Scalar::all(mock::reads));
        if (mock::decoderError) CV_Error(Error::StsError, "Injected decode failure");
        return true;
    }
};
}

#define VideoCapture ScriptedCapture
#include "vision/capture.cpp"
#undef VideoCapture

static void check(bool ok, const char *message)
{
    if (!ok) throw std::runtime_error(message);
}

int main()
{
    using namespace scara;
    try
    {
        {
            Camera camera;
            mock::allowOpen = false;
            check(!camera.open(), "Failed open was not reported");
            check(camera.read().empty(), "Failed open returned stale data");
            mock::allowOpen = true;
            check(camera.open(), "Source open failed");
            check(mock::queueSize == 1, "Persistent camera should request one buffer");
            check(mock::reads == 1, "Open read ahead of the caller");
            check(mock::mode == cv::Size(Camera::Width, Camera::Height), "Open did not set the calibrated capture mode");
            mock::dropFrame = true;
            check(camera.read().empty() && mock::reads == 2, "Read retried a missing frame");

            mock::dropFrame = false;
            cv::Mat previous = camera.read();
            check(!previous.empty() && previous.at<uchar>(0, 0) == 3, "Next call failed to recover");
            cv::Mat next = camera.read();
            check(!next.empty() && previous.at<uchar>(0, 0) == 3 && next.at<uchar>(0, 0) == 4,
                  "Another read modified the previous frame");

            mock::decoderError = true;
            bool decoderErrorSeen = false;
            try { camera.read(); }
            catch (const cv::Exception &e) { decoderErrorSeen = e.err == "Injected decode failure"; }
            check(decoderErrorSeen && mock::reads == 5, "Lost the original decoder error");
            mock::decoderError = false;
            camera.close();
            check(mock::releases == 1 && camera.read().empty(), "Closed source delivered a frame");
            check(camera.open(), "Reopen failed");
            check(!camera.read().empty(), "Reopen did not deliver a frame");
        }
        // 离开作用域时由 ~Camera() 自动释放底层句柄。
        check(mock::releases == 2, "Destructor did not release active capture handle");
        std::cout << "PASS one read per call, failure, recovery, frame lifetime, close, reopen and RAII destructor\n";
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
