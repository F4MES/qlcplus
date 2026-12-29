/*
  Q Light Controller Plus - TRACK
  trackqr.h

  TRACK_APP_GAMES_R733: a QR code of a short text (the address of a game's page), so that nothing has to be fetched for it: ISO/IEC 18004, bytes, level M,
  versions 1 to 5 (84 letters at the most), the mask with the lowest penalty. Plain C++, no Qt.
*/

#ifndef TRACKQR_H
#define TRACKQR_H

#include <cstdlib>
#include <string>
#include <vector>

class TrackQr
{
public:
    explicit TrackQr(const std::string &text) { make(text); }
    int size() const { return m_n; }                         // modules a side; 0: too long
    bool dark(int x, int y) const { return m_dark[size_t(y * m_n + x)] != 0; }
    std::string bits() const
    {
        std::string out;
        for (unsigned char v : m_dark)
            out += v != 0 ? '1' : '0';
        return out;
    }

private:
    int m_n = 0;
    std::vector<unsigned char> m_dark, m_fixed;

    void set(int x, int y, bool on)
    {
        m_dark[size_t(y * m_n + x)] = on ? 1 : 0;
        m_fixed[size_t(y * m_n + x)] = 1;
    }
    static int times(int a, int b)                           // in GF(256), 0x11D
    {
        int z = 0;
        for (int i = 7; i >= 0; i--)
        {
            z = (z << 1) ^ ((z >> 7) * 0x11D);
            z ^= ((b >> i) & 1) * a;
        }
        return z;
    }
    static std::vector<int> check(const std::vector<int> &data, int count)
    {
        std::vector<int> of(size_t(count), 0), rest(size_t(count), 0);
        of[size_t(count - 1)] = 1;
        int root = 1;
        for (int i = 0; i < count; i++)
        {
            for (size_t j = 0; j < of.size(); j++)
            {
                of[j] = times(of[j], root);
                if (j + 1 < of.size())
                    of[j] ^= of[j + 1];
            }
            root = times(root, 2);
        }
        for (int b : data)
        {
            const int f = b ^ rest[0];
            rest.erase(rest.begin());
            rest.push_back(0);
            for (size_t j = 0; j < rest.size(); j++)
                rest[j] ^= times(of[j], f);
        }
        return rest;
    }
    void make(const std::string &text)
    {
        // level M: how many data bytes, check bytes a block, blocks
        static const int table[5][3] = { { 16, 10, 1 }, { 28, 16, 1 }, { 44, 26, 1 }, { 64, 18, 2 }, { 86, 24, 2 } };
        int v = 0;
        while (v < 5 && int(text.size()) + 2 > table[v][0])
            v++;
        if (v >= 5)
            return;
        const int room = table[v][0], checks = table[v][1], blocks = table[v][2];
        m_n = 21 + 4 * v;
        m_dark.assign(size_t(m_n * m_n), 0);
        m_fixed.assign(size_t(m_n * m_n), 0);

        // the bytes: 0100, how many, the letters, 0000, and what fills it up
        std::vector<int> bit;
        const auto put = [&bit](int value, int n) { for (int i = n - 1; i >= 0; i--) bit.push_back((value >> i) & 1); };
        put(4, 4);
        put(int(text.size()), 8);
        for (char c : text)
            put(static_cast<unsigned char>(c), 8);
        put(0, 4);
        std::vector<int> data;
        for (size_t i = 0; i + 8 <= bit.size(); i += 8)
        {
            int b = 0;
            for (size_t k = 0; k < 8; k++)
                b = (b << 1) | bit[i + k];
            data.push_back(b);
        }
        for (int fill = 0xEC; int(data.size()) < room; fill ^= 0xEC ^ 0x11)
            data.push_back(fill);
        std::vector<int> all;
        std::vector<std::vector<int> > part, extra;
        for (int i = 0; i < blocks; i++)
        {
            const int one = room / blocks;                   // (they are equal in these five)
            part.push_back(std::vector<int>(data.begin() + i * one, data.begin() + (i + 1) * one));
            extra.push_back(check(part.back(), checks));
        }
        for (size_t k = 0; k < part[0].size(); k++)
            for (const std::vector<int> &p : part)
                all.push_back(p[k]);
        for (size_t k = 0; k < extra[0].size(); k++)
            for (const std::vector<int> &p : extra)
                all.push_back(p[k]);

        // what stands still: the three corners, the lines between them, the small square
        const auto corner = [this](int cx, int cy) {
            for (int dy = -4; dy <= 4; dy++)
                for (int dx = -4; dx <= 4; dx++)
                {
                    const int x = cx + dx, y = cy + dy, d = std::abs(dx) > std::abs(dy) ? std::abs(dx) : std::abs(dy);
                    if (x >= 0 && x < m_n && y >= 0 && y < m_n)
                        set(x, y, d != 2 && d != 4);
                }
        };
        for (int i = 0; i < m_n; i++)
        {
            set(6, i, i % 2 == 0);
            set(i, 6, i % 2 == 0);
        }
        corner(3, 3);
        corner(m_n - 4, 3);
        corner(3, m_n - 4);
        if (v > 0)
            for (int dy = -2; dy <= 2; dy++)
                for (int dx = -2; dx <= 2; dx++)
                    set(m_n - 7 + dx, m_n - 7 + dy, (std::abs(dx) > std::abs(dy) ? std::abs(dx) : std::abs(dy)) != 1);
        format(0);

        // the bytes, two columns at a time from the right, up and down
        size_t at = 0;
        for (int right = m_n - 1; right >= 1; right -= 2)
        {
            if (right == 6)
                right = 5;
            for (int k = 0; k < m_n; k++)
                for (int j = 0; j < 2; j++)
                {
                    const int x = right - j, y = ((right + 1) & 2) == 0 ? m_n - 1 - k : k;
                    if (m_fixed[size_t(y * m_n + x)] != 0)
                        continue;
                    m_dark[size_t(y * m_n + x)] = at / 8 < all.size() && ((all[at / 8] >> (7 - at % 8)) & 1) != 0 ? 1 : 0;
                    at++;
                }
        }
        int best = 0;
        long least = -1;
        for (int m = 0; m < 8; m++)
        {
            mask(m);
            format(m);
            const long p = penalty();
            if (least < 0 || p < least)
            {
                least = p;
                best = m;
            }
            mask(m);                                         // (twice is as it was)
        }
        mask(best);
        format(best);
    }
    void format(int m)
    {
        const int data = m;                                  // level M is 00
        int rest = data;
        for (int i = 0; i < 10; i++)
            rest = (rest << 1) ^ ((rest >> 9) * 0x537);
        const int all = ((data << 10) | rest) ^ 0x5412;
        const auto bit = [all](int i) { return ((all >> i) & 1) != 0; };
        for (int i = 0; i <= 5; i++)
            set(8, i, bit(i));
        set(8, 7, bit(6));
        set(8, 8, bit(7));
        set(7, 8, bit(8));
        for (int i = 9; i < 15; i++)
            set(14 - i, 8, bit(i));
        for (int i = 0; i < 8; i++)
            set(m_n - 1 - i, 8, bit(i));
        for (int i = 8; i < 15; i++)
            set(8, m_n - 15 + i, bit(i));
        set(8, m_n - 8, true);
    }
    void mask(int m)
    {
        for (int y = 0; y < m_n; y++)
            for (int x = 0; x < m_n; x++)
            {
                if (m_fixed[size_t(y * m_n + x)] != 0)
                    continue;
                const bool turn = m == 0 ? (x + y) % 2 == 0 : m == 1 ? y % 2 == 0 : m == 2 ? x % 3 == 0 : m == 3 ? (x + y) % 3 == 0
                                : m == 4 ? (x / 3 + y / 2) % 2 == 0 : m == 5 ? x * y % 2 + x * y % 3 == 0
                                : m == 6 ? (x * y % 2 + x * y % 3) % 2 == 0 : ((x + y) % 2 + x * y % 3) % 2 == 0;
                if (turn)
                    m_dark[size_t(y * m_n + x)] ^= 1;
            }
    }
    long penalty() const
    {
        long p = 0;
        int count = 0;
        for (int way = 0; way < 2; way++)
            for (int a = 0; a < m_n; a++)
            {
                int run = 0;
                bool was = false;
                for (int b = 0; b < m_n; b++)
                {
                    const bool on = way == 0 ? dark(b, a) : dark(a, b);
                    run = b > 0 && on == was ? run + 1 : 1;
                    p += run == 5 ? 3 : run > 5 ? 1 : 0;
                    was = on;
                    count += way == 0 && on ? 1 : 0;
                }
            }
        for (int y = 0; y + 1 < m_n; y++)
            for (int x = 0; x + 1 < m_n; x++)
                p += dark(x, y) == dark(x + 1, y) && dark(x, y) == dark(x, y + 1) && dark(x, y) == dark(x + 1, y + 1) ? 3 : 0;
        return p + 10L * (std::abs(count * 20 - m_n * m_n * 10) / (m_n * m_n));
    }
};

#endif // TRACKQR_H
