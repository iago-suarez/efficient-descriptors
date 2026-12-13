/**
 * Headless version of the two upstream demos (homography_demo.cpp, stereo_demo.cpp).
 *
 * Runs the same pipeline (ORB detector with 1000 points, cross-checked Hamming brute-force
 * matching, RANSAC) with the released BAD and HashSIFT descriptors and with ORB as baseline,
 * prints inlier counts and description times, saves the match images that the upstream demos
 * show with cv::imshow, and finishes with "[demo] RESULT: PASS|FAIL".
 *
 * Usage: headless_demo [imgs_dir] [output_dir]
 *   imgs_dir   default: imgs (the upstream folder)
 *   output_dir default: $DEMO_OUTPUT_DIR, otherwise a new temporary directory
 */
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include <opencv2/opencv.hpp>
#include <opencv2/core/utils/filesystem.hpp>
#include "BAD.h"
#include "HashSIFT.h"

namespace {

struct Result {
  std::string name;
  size_t detected = 0;
  size_t matched = 0;
  size_t inliers = 0;
  double describe_ms = 0;
};

double describe(const cv::Ptr<cv::Feature2D> &descriptor, const cv::Mat &img,
                std::vector<cv::KeyPoint> &kps, cv::Mat &descrs) {
  // Best of 5 runs, like a simple micro benchmark
  double best = 1e30;
  for (int i = 0; i < 5; i++) {
    std::vector<cv::KeyPoint> k = kps;
    auto t0 = std::chrono::steady_clock::now();
    descriptor->compute(img, k, descrs);
    auto t1 = std::chrono::steady_clock::now();
    best = std::min(best, std::chrono::duration<double, std::milli>(t1 - t0).count());
    if (i == 4) kps = k;
  }
  return best;
}

Result homography(const std::string &name, const cv::Ptr<cv::Feature2D> &descriptor,
                  const std::string &imgs, const std::string &out) {
  Result r;
  r.name = name;
  auto detector = cv::ORB::create(1000);
  cv::Mat pattern = cv::imread(imgs + "/pattern.jpg", cv::IMREAD_GRAYSCALE);
  cv::Mat query = cv::imread(imgs + "/query.jpg", cv::IMREAD_GRAYSCALE);
  if (pattern.empty() || query.empty()) {
    std::cerr << "[demo] cannot read images in " << imgs << std::endl;
    return r;
  }
  cv::resize(pattern, pattern, cv::Size(450, 580));
  cv::resize(query, query, cv::Size(360, 640));

  std::vector<cv::KeyPoint> trainKps, queryKps;
  cv::Mat trainDescrs, queryDescrs;
  detector->detect(pattern, trainKps);
  detector->detect(query, queryKps);
  r.detected = queryKps.size();
  descriptor->compute(pattern, trainKps, trainDescrs);
  r.describe_ms = describe(descriptor, query, queryKps, queryDescrs);

  cv::BFMatcher matcher(cv::NORM_HAMMING, true);
  std::vector<cv::DMatch> matches;
  matcher.match(queryDescrs, trainDescrs, matches);
  std::sort(matches.begin(), matches.end());
  r.matched = matches.size();

  std::vector<cv::DMatch> good;
  if (matches.size() >= 8) {
    std::vector<cv::Point2f> src(matches.size()), dst(matches.size());
    for (size_t i = 0; i < matches.size(); i++) {
      src[i] = trainKps[matches[i].trainIdx].pt;
      dst[i] = queryKps[matches[i].queryIdx].pt;
    }
    std::vector<unsigned char> mask(src.size());
    cv::Mat H = cv::findHomography(src, dst, cv::RHO, 3, mask);
    if (!H.empty())
      for (size_t i = 0; i < mask.size(); i++)
        if (mask[i]) good.push_back(matches[i]);
  }
  r.inliers = good.size();

  cv::Mat vis;
  cv::drawMatches(query, queryKps, pattern, trainKps, good, vis, CV_RGB(0, 255, 0), CV_RGB(255, 0, 0));
  cv::imwrite(out + "/homography_" + name + ".png", vis);
  return r;
}

Result stereo(const std::string &name, const cv::Ptr<cv::Feature2D> &descriptor,
              const std::string &imgs, const std::string &out) {
  Result r;
  r.name = name;
  cv::Mat img1 = cv::imread(imgs + "/1403638539877829376.png", cv::IMREAD_GRAYSCALE);
  cv::Mat img2 = cv::imread(imgs + "/1403638543027829504.png", cv::IMREAD_GRAYSCALE);
  if (img1.empty() || img2.empty()) {
    std::cerr << "[demo] cannot read EuRoC images in " << imgs << std::endl;
    return r;
  }
  auto detector = cv::ORB::create(1000);
  std::vector<cv::KeyPoint> kps1, kps2;
  cv::Mat d1, d2;
  detector->detect(img1, kps1);
  detector->detect(img2, kps2);
  r.detected = kps1.size();
  r.describe_ms = describe(descriptor, img1, kps1, d1);
  descriptor->compute(img2, kps2, d2);

  auto matcher = cv::BFMatcher::create(cv::NORM_HAMMING, true);
  std::vector<cv::DMatch> matches;
  matcher->match(d1, d2, matches);
  r.matched = matches.size();

  std::vector<cv::Point2f> p1, p2;
  for (auto &m : matches) {
    p1.push_back(kps1[m.queryIdx].pt);
    p2.push_back(kps2[m.trainIdx].pt);
  }
  std::vector<cv::DMatch> good;
  if (matches.size() >= 8) {
    // Fixed seed so that the RANSAC result is repeatable
    cv::setRNGSeed(0);
    cv::Mat mask;
    cv::Mat F = cv::findFundamentalMat(p1, p2, cv::FM_RANSAC, 3., 0.99, mask);
    if (!F.empty())
      for (int i = 0; i < mask.rows; i++)
        if (mask.at<uchar>(i)) good.push_back(matches[i]);
  }
  r.inliers = good.size();

  cv::Mat vis;
  cv::drawMatches(img1, kps1, img2, kps2, good, vis, CV_RGB(0, 255, 0), CV_RGB(255, 0, 0));
  cv::imwrite(out + "/stereo_" + name + ".png", vis);
  return r;
}

void print(const std::string &title, const std::vector<Result> &rs) {
  std::cout << "\n=== " << title << " ===" << std::endl;
  std::cout << std::left << std::setw(14) << "descriptor" << std::right << std::setw(9) << "detected"
            << std::setw(9) << "matched" << std::setw(9) << "inliers" << std::setw(10) << "inlier%"
            << std::setw(14) << "describe_ms" << std::endl;
  for (auto &r : rs) {
    double pct = r.detected ? 100.0 * r.inliers / r.detected : 0;
    std::cout << std::left << std::setw(14) << r.name << std::right << std::setw(9) << r.detected
              << std::setw(9) << r.matched << std::setw(9) << r.inliers << std::setw(9) << std::fixed
              << std::setprecision(1) << pct << "%" << std::setw(14) << std::setprecision(2)
              << r.describe_ms << std::endl;
  }
}

}  // namespace

int main(int argc, char *argv[]) {
  std::string imgs = argc > 1 ? argv[1] : "imgs";
  std::string out;
  if (argc > 2) {
    out = argv[2];
  } else if (const char *env = std::getenv("DEMO_OUTPUT_DIR")) {
    out = env;
  } else {
    // Fresh temporary directory name from OpenCV (honours $OPENCV_TEMP_PATH / $TMPDIR)
    out = cv::tempfile("_bad_demo");
  }
  cv::utils::fs::createDirectories(out);
  std::cout << "[demo] OpenCV " << CV_VERSION << ", threads: " << cv::getNumThreads()
            << ", output dir: " << out << std::endl;

  using upm::BAD;
  using upm::HashSIFT;

  std::vector<Result> h, s;
  h.push_back(homography("BAD512", BAD::create(1.0f, BAD::SIZE_512_BITS), imgs, out));
  h.push_back(homography("BAD256", BAD::create(1.0f, BAD::SIZE_256_BITS), imgs, out));
  h.push_back(homography("HashSIFT512", HashSIFT::create(1.0f, HashSIFT::SIZE_512_BITS), imgs, out));
  h.push_back(homography("HashSIFT256", HashSIFT::create(1.0f, HashSIFT::SIZE_256_BITS), imgs, out));
  h.push_back(homography("ORB", cv::ORB::create(1000), imgs, out));
  print("Planar homography (imgs/pattern.jpg vs imgs/query.jpg, RHO 3px)", h);

  s.push_back(stereo("BAD256", BAD::create(1.0f, BAD::SIZE_256_BITS), imgs, out));
  s.push_back(stereo("BAD512", BAD::create(1.0f, BAD::SIZE_512_BITS), imgs, out));
  s.push_back(stereo("HashSIFT256", HashSIFT::create(1.0f, HashSIFT::SIZE_256_BITS), imgs, out));
  s.push_back(stereo("HashSIFT512", HashSIFT::create(1.0f, HashSIFT::SIZE_512_BITS), imgs, out));
  s.push_back(stereo("ORB", cv::ORB::create(1000), imgs, out));
  print("Fundamental matrix (EuRoC MH05 pair, RANSAC 3px)", s);

  // Pass criteria: the README reports 64 inliers (6.4%) for BAD512 on the homography pair and
  // 2.4% for ORB. Require BAD512 and HashSIFT512 to beat ORB there, and every descriptor to give
  // a non-trivial fundamental-matrix inlier set on the EuRoC pair, with BAD256 (the upstream
  // stereo_demo setting) above ORB.
  const Result &bad = h[0], &hs = h[2], &orb = h[4];
  bool ok = bad.inliers >= 30 && bad.inliers > orb.inliers && hs.inliers > orb.inliers;
  for (auto &r : s) ok = ok && r.inliers >= 30;
  ok = ok && s[0].inliers > s[4].inliers;
  std::cout << "\n[demo] homography: BAD512 " << bad.inliers << " inliers vs ORB " << orb.inliers
            << " (README: 64 vs ~24)" << std::endl;
  std::cout << "[demo] images written to " << out << std::endl;
  std::cout << "[demo] RESULT: " << (ok ? "PASS" : "FAIL") << std::endl;
  return ok ? 0 : 1;
}
