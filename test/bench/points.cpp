// 用课堂安装表输出轴目标和换肘位，供 90 格台架检查。
#include "app/site.hpp"
#include <filesystem>
#include <iomanip>
#include <iostream>

static int points(const std::string &path)
{
    scara::SiteConfig site;
    if (!site.load(path))
    {
        std::cerr << "请核对安装表的双肘、四个像素角点、三个示教角和盘外弃子位\n";
        return 1;
    }
    auto transfer = site.arm.transferPose();
    std::cout << std::setprecision(12) << "{\"straight_deg\":" << site.arm.j3StraightDeg()
              << ",\"transfer_deg\":[" << transfer.j2Deg << "," << transfer.j3Deg
              << "],\"points\":[";
    for (int row = 0; row < scara::Rows; ++row)
        for (int col = 0; col < scara::Columns; ++col)
        {
            if (row || col) std::cout << ',';
            auto p = site.cells[row][col];
            std::cout << "{\"row\":" << row << ",\"col\":" << col << ",\"joint_deg\":["
                      << p.j2Deg << ',' << p.j3Deg << "]}";
        }
    std::cout << "]}\n";
    return 0;
}

#ifdef _WIN32
int wmain(int argc, wchar_t **argv)
#else
int main(int argc, char **argv)
#endif
{
    return argc == 2 ? points(std::filesystem::path(argv[1]).u8string()) : 2;
}
