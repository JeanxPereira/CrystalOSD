// HDD OSD 0x002A6B10: the S=1 microprogram of the Browser's icon, 119 instructions, its upper and lower halves in order.
template <class A>
void IconVu<A>::program1(int32_t pc) {
    bool taken = false;
    int32_t target = 0;
    switch (pc) {
    case 0: goto L0;
    case 22: goto L22;
    case 87: goto L87;
    default: return;
    }
L0:
    begin(); setInt(1, m_vi[0] + 0, false);
    begin(); setInt(2, m_vi[0] + 4, false);
    begin(); setInt(3, m_vi[0] + 16, false);
    begin(); setInt(15, 5, false);
    begin(); load(15, 31, m_vi[0] + 24);
    goto L91;
L5:
    begin(); setInt(14, m_vi[0] + 32767, false);
    begin(); setInt(14, m_vi[14] + 1, false);
    begin(); setInt(1, m_vi[0] + 8, false);
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 9, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 10, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 11, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 12, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 1, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 2, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 3, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin();
    begin();
    m_tpc = 22;
    return;
L22:
    begin(); setInt(1, m_top, false);
    begin(); setInt(10, loadInt(m_vi[1], 8), false);
    begin(); setInt(11, m_vi[0] + 32767, false);
    begin(); setInt(10, m_vi[11] & m_vi[10], false);
    begin(); load(15, 15, m_vi[1] + 0);
    begin(); setInt(3, m_vi[1] + 1, false);
    begin(); setInt(2, m_vi[1] + 277, false);
    begin(); store(15, 15, m_vi[2] + 0);
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 20, at); }
    begin(); setInt(7, m_vi[2] + 2, false);
    begin(); setInt(8, m_vi[2] + 1, false);
    begin(); setInt(9, m_vi[2] + 3, false);
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 3, 20, 2, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 4, 20, 3, 25); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 19); commit(u, false); }
    begin();
    begin();
    begin();
    begin(); { Fmac u = fmac(Fn::MAX, Second::Lane, 15, 19, 0, 0, 19); commit(u, false); }
    begin();
    begin(); setInt(12, m_vi[0] + 32, false);
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 20, at); }
L49:
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 9, 19, 0, kAcc); divide(0, 3, 25, 3); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 10, 19, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 11, 19, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 12, 19, 3, 15); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 3, 20, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 25, 0, 0, 28); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 23, 0, 0, 23); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 4, 20, 3, 18); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Vf, 15, 22, 15, 0, 19); commit(u, false); }
    begin(); { Fmac u = ftoi(15, 28, 27, 16); m_i = 0x437f0000u; commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 28, 30, 0, 17); store(15, 23, m_vi[8] + 0); commit(u, false); }
    begin(); setInt(8, m_vi[8] + 3, false);
    begin(); { Fmac u = fmac(Fn::MINI, Second::I, 15, 19, 0, 0, 19); move(15, 25, 18); commit(u, false); }
    begin(); store(15, 27, m_vi[9] + 0);
    begin(); { Fmac u = cross(false, 14, 17, 26, kAcc); setInt(9, m_vi[9] + 3, false); commit(u, false); }
    begin(); { Fmac u = cross(true, 14, 26, 17, 16); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); } commit(u, false); }
    begin(); { Fmac u = ftoi(15, 19, 18, 1); m_i = 0x3f800000u; commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); move(15, 30, 29); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); move(15, 29, 28); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Lane, 2, 16, 31, 0, 16); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 20, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 19); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 29, 30, 0, 26); store(15, 18, m_vi[7] + 0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 2, 16, 0, 3, 16); setInt(7, m_vi[7] + 3, false); commit(u, true); }
    begin();
    begin(); { Fmac u = fmac(Fn::MAX, Second::Lane, 15, 19, 0, 0, 19); commit(u, false); }
    begin();
    begin(); setInt(13, m_mac & m_vi[12], true);
    begin(); taken = branchRead(13) != branchRead(0);
    begin();
    if (taken) goto L89;
L81:
    begin(); setInt(10, m_vi[10] + (-1), false);
    begin(); taken = branchRead(10) != branchRead(0);
    begin();
    if (taken) goto L49;
L84:
    begin(); kick(m_vi[2]);
    begin();
    begin();
    m_tpc = 87;
    return;
L87:
    begin();
    begin();
    goto L22;
L89:
    begin();
    begin(); storeInt(1, m_vi[14], m_vi[9] + -3);
    goto L81;
L91:
    begin(); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 8, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 9, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 8, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 8, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 8, 3, 12); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 9, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 10, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 9, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 9, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 9, 3, 13); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 12, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 10, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 11, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 10, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 10, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 10, 3, 14); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 13, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 11, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 11, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 11, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 11, 3, 15); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 14, at); } commit(u, false); }
    begin();
    begin();
    begin();
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 15, at); }
    begin();
    begin(); target = m_vi[15];
    begin();
    switch (target) {
    case 5: goto L5;
    default: return;
    }
}

// HDD OSD 0x002A6ED0: the S=2 microprogram of the Browser's icon, 135 instructions, its upper and lower halves in order.
template <class A>
void IconVu<A>::program2(int32_t pc) {
    bool taken = false;
    int32_t target = 0;
    switch (pc) {
    case 0: goto L0;
    case 23: goto L23;
    case 99: goto L99;
    default: return;
    }
L0:
    begin(); setInt(1, m_vi[0] + 0, false);
    begin(); setInt(2, m_vi[0] + 4, false);
    begin(); setInt(3, m_vi[0] + 16, false);
    begin(); setInt(15, 5, false);
    begin(); load(15, 31, m_vi[0] + 24);
    goto L107;
L5:
    begin(); setInt(14, m_vi[0] + 32767, false);
    begin(); setInt(14, m_vi[14] + 1, false);
    begin(); setInt(1, m_vi[0] + 8, false);
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 9, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 10, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 11, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 12, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 1, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 2, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 3, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 13, at); }
    begin();
    begin();
    m_tpc = 23;
    return;
L23:
    begin(); setInt(1, m_top, false);
    begin(); setInt(10, loadInt(m_vi[1], 8), false);
    begin(); setInt(11, m_vi[0] + 32767, false);
    begin(); setInt(10, m_vi[11] & m_vi[10], false);
    begin(); load(15, 15, m_vi[1] + 0);
    begin(); setInt(3, m_vi[1] + 1, false);
    begin(); setInt(2, m_vi[1] + 301, false);
    begin(); store(15, 15, m_vi[2] + 0);
    begin(); setInt(7, m_vi[2] + 2, false);
    begin(); setInt(8, m_vi[2] + 1, false);
    begin(); setInt(9, m_vi[2] + 3, false);
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); }
    begin();
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 15, 13, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 13, 1, 20); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 14); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 3, 20, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 4, 20, 3, 25); commit(u, false); }
    begin();
    begin();
    begin();
L52:
    begin(); { Fmac u = fmac(Fn::MAX, Second::Lane, 15, 14, 0, 0, 14); divide(0, 3, 25, 3); commit(u, false); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); }
    begin();
    begin();
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 29, 30, 0, 26); commit(u, false); }
    begin();
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 25, 0, 0, 28); commit(u, false); }
    begin();
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 23, 0, 0, 23); commit(u, false); }
    begin();
    begin(); { Fmac u = ftoi(15, 28, 27, 16); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 9, 14, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 10, 14, 1, kAcc); store(15, 23, m_vi[8] + 0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 11, 14, 2, kAcc); setInt(8, m_vi[8] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 12, 14, 3, 14); store(15, 27, m_vi[9] + 0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 28, 30, 0, 27); setInt(9, m_vi[9] + 3, false); commit(u, false); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Vf, 15, 22, 14, 0, 14); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); { Fmac u = cross(false, 14, 27, 26, kAcc); move(15, 30, 29); commit(u, false); }
    begin(); { Fmac u = cross(true, 14, 26, 27, 19); move(15, 29, 28); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 15, 13, 0, kAcc); m_i = 0x437f0000u; commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MINI, Second::I, 15, 14, 0, 0, 14); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 13, 1, 20); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Lane, 2, 19, 31, 0, 19); commit(u, false); }
    begin();
    begin(); { Fmac u = ftoi(15, 14, 14, 1); commit(u, false); }
    begin();
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 2, 19, 0, 3, 19); setInt(12, m_vi[0] + 32, false); commit(u, true); }
    begin();
    begin(); store(15, 14, m_vi[7] + 0);
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); setInt(7, m_vi[7] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); setInt(13, m_mac & m_vi[12], true); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 3, 20, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 4, 20, 3, 25); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 14); taken = branchRead(13) != branchRead(0); commit(u, false); }
    begin();
    if (taken) goto L101;
L93:
    begin(); setInt(10, m_vi[10] + (-1), false);
    begin(); taken = branchRead(10) != branchRead(0);
    begin();
    if (taken) goto L52;
L96:
    begin(); kick(m_vi[2]);
    begin();
    begin();
    m_tpc = 99;
    return;
L99:
    begin();
    begin();
    goto L23;
L101:
    begin(); storeInt(1, m_vi[14], m_vi[9] + -3);
    begin();
    begin();
    begin();
    begin();
    begin();
    goto L93;
L107:
    begin(); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 8, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 9, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 8, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 8, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 8, 3, 12); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 9, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 10, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 9, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 9, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 9, 3, 13); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 12, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 10, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 11, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 10, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 10, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 10, 3, 14); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 13, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 11, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 11, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 11, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 11, 3, 15); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 14, at); } commit(u, false); }
    begin();
    begin();
    begin();
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 15, at); }
    begin();
    begin(); target = m_vi[15];
    begin();
    switch (target) {
    case 5: goto L5;
    default: return;
    }
}

// HDD OSD 0x002A7310: the S=4 microprogram of the Browser's icon, 136 instructions, its upper and lower halves in order.
template <class A>
void IconVu<A>::program4(int32_t pc) {
    bool taken = false;
    int32_t target = 0;
    switch (pc) {
    case 0: goto L0;
    case 23: goto L23;
    case 100: goto L100;
    default: return;
    }
L0:
    begin(); setInt(1, m_vi[0] + 0, false);
    begin(); setInt(2, m_vi[0] + 4, false);
    begin(); setInt(3, m_vi[0] + 16, false);
    begin(); setInt(15, 5, false);
    begin(); load(15, 31, m_vi[0] + 24);
    goto L108;
L5:
    begin(); setInt(14, m_vi[0] + 32767, false);
    begin(); setInt(14, m_vi[14] + 1, false);
    begin(); setInt(1, m_vi[0] + 8, false);
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 9, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 10, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 11, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 12, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 1, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 2, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 3, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 13, at); }
    begin();
    begin();
    m_tpc = 23;
    return;
L23:
    begin(); setInt(1, m_top, false);
    begin(); setInt(10, loadInt(m_vi[1], 8), false);
    begin(); setInt(11, m_vi[0] + 32767, false);
    begin(); setInt(10, m_vi[11] & m_vi[10], false);
    begin(); load(15, 15, m_vi[1] + 0);
    begin(); setInt(3, m_vi[1] + 1, false);
    begin(); setInt(2, m_vi[1] + 344, false);
    begin(); store(15, 15, m_vi[2] + 0);
    begin(); setInt(7, m_vi[2] + 2, false);
    begin(); setInt(8, m_vi[2] + 1, false);
    begin(); setInt(9, m_vi[2] + 3, false);
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 17, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 18, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 15, 13, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 13, 1, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 17, 13, 2, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 18, 13, 3, 20); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 14); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 3, 20, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 4, 20, 3, 25); commit(u, false); }
    begin();
    begin();
    begin();
L53:
    begin(); { Fmac u = fmac(Fn::MAX, Second::Lane, 15, 14, 0, 0, 14); divide(0, 3, 25, 3); commit(u, false); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 17, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 18, at); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 29, 30, 0, 26); commit(u, false); }
    begin();
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 25, 0, 0, 28); commit(u, false); }
    begin();
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 23, 0, 0, 23); commit(u, false); }
    begin();
    begin(); { Fmac u = ftoi(15, 28, 27, 16); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 9, 14, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 10, 14, 1, kAcc); store(15, 23, m_vi[8] + 0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 11, 14, 2, kAcc); setInt(8, m_vi[8] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 12, 14, 3, 14); store(15, 27, m_vi[9] + 0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 28, 30, 0, 27); setInt(9, m_vi[9] + 3, false); commit(u, false); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Vf, 15, 22, 14, 0, 14); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); { Fmac u = cross(false, 14, 27, 26, kAcc); move(15, 30, 29); commit(u, false); }
    begin(); { Fmac u = cross(true, 14, 26, 27, 19); move(15, 29, 28); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 15, 13, 0, kAcc); m_i = 0x437f0000u; commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MINI, Second::I, 15, 14, 0, 0, 14); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 13, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Lane, 2, 19, 31, 0, 19); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 17, 13, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = ftoi(15, 14, 14, 1); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 18, 13, 3, 20); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 2, 19, 0, 3, 19); setInt(12, m_vi[0] + 32, false); commit(u, true); }
    begin();
    begin(); store(15, 14, m_vi[7] + 0);
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); setInt(7, m_vi[7] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); setInt(13, m_mac & m_vi[12], true); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 3, 20, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 4, 20, 3, 25); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 14); taken = branchRead(13) != branchRead(0); commit(u, false); }
    begin();
    if (taken) goto L102;
L94:
    begin(); setInt(10, m_vi[10] + (-1), false);
    begin(); taken = branchRead(10) != branchRead(0);
    begin();
    if (taken) goto L53;
L97:
    begin(); kick(m_vi[2]);
    begin();
    begin();
    m_tpc = 100;
    return;
L100:
    begin();
    begin();
    goto L23;
L102:
    begin(); storeInt(1, m_vi[14], m_vi[9] + -3);
    begin();
    begin();
    begin();
    begin();
    begin();
    goto L94;
L108:
    begin(); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 8, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 9, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 8, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 8, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 8, 3, 12); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 9, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 10, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 9, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 9, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 9, 3, 13); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 12, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 10, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 11, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 10, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 10, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 10, 3, 14); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 13, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 11, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 11, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 11, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 11, 3, 15); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 14, at); } commit(u, false); }
    begin();
    begin();
    begin();
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 15, at); }
    begin();
    begin(); target = m_vi[15];
    begin();
    switch (target) {
    case 5: goto L5;
    default: return;
    }
}

// HDD OSD 0x002A7760: the S=6 microprogram of the Browser's icon, 123 instructions, its upper and lower halves in order.
template <class A>
void IconVu<A>::program6(int32_t pc) {
    bool taken = false;
    int32_t target = 0;
    switch (pc) {
    case 0: goto L0;
    case 24: goto L24;
    case 91: goto L91;
    default: return;
    }
L0:
    begin(); setInt(1, m_vi[0] + 0, false);
    begin(); setInt(2, m_vi[0] + 4, false);
    begin(); setInt(3, m_vi[0] + 16, false);
    begin(); setInt(15, 5, false);
    begin(); load(15, 31, m_vi[0] + 24);
    goto L95;
L5:
    begin(); setInt(14, m_vi[0] + 32767, false);
    begin(); setInt(14, m_vi[14] + 1, false);
    begin(); setInt(1, m_vi[0] + 8, false);
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 9, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 10, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 11, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 12, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 1, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 2, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 3, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 13, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 14, at); }
    begin();
    begin();
    m_tpc = 24;
    return;
L24:
    begin(); setInt(1, m_top, false);
    begin(); setInt(10, loadInt(m_vi[1], 8), false);
    begin(); setInt(11, m_vi[0] + 32767, false);
    begin(); setInt(10, m_vi[11] & m_vi[10], false);
    begin(); load(15, 19, m_vi[1] + 0);
    begin(); setInt(3, m_vi[1] + 1, false);
    begin(); setInt(2, m_vi[1] + 364, false);
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 17, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 18, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 15, 13, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 13, 1, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 17, 13, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 18, 13, 3, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 15, 14, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 14, 1, 20); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); } commit(u, false); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); }
    begin(); store(15, 19, m_vi[2] + 0);
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); setInt(7, m_vi[2] + 2, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); setInt(8, m_vi[2] + 1, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); setInt(9, m_vi[2] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 19); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); commit(u, false); }
L49:
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 3, 20, 2, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 4, 20, 3, 25); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MAX, Second::Lane, 15, 19, 0, 0, 19); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 17, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 29, 30, 0, 26); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 18, at); } commit(u, false); }
    begin();
    begin(); divide(0, 3, 25, 3);
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 9, 19, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 10, 19, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 11, 19, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 12, 19, 3, 19); commit(u, false); }
    begin(); setInt(12, m_vi[0] + 32, false);
    begin();
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 25, 0, 0, 28); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Vf, 14, 22, 19, 0, 19); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 23, 0, 0, 23); commit(u, false); }
    begin();
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 28, 30, 0, 27); commit(u, false); }
    begin(); { Fmac u = ftoi(15, 28, 21, 16); m_i = 0x437f0000u; commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MINI, Second::I, 15, 19, 0, 0, 19); store(15, 23, m_vi[8] + 0); commit(u, false); }
    begin(); setInt(8, m_vi[8] + 3, false);
    begin(); { Fmac u = cross(false, 14, 27, 26, kAcc); move(15, 30, 29); commit(u, false); }
    begin(); { Fmac u = cross(true, 14, 26, 27, 25); store(15, 21, m_vi[9] + 0); commit(u, false); }
    begin(); { Fmac u = ftoi(15, 19, 19, 1); setInt(9, m_vi[9] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 15, 13, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 13, 1, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Lane, 2, 25, 31, 0, 25); move(15, 29, 28); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 17, 13, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 18, 13, 3, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 15, 14, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 2, 25, 0, 3, 25); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); } commit(u, true); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 14, 1, 20); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); store(15, 19, m_vi[7] + 0);
    begin(); setInt(7, m_vi[7] + 3, false);
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); setInt(13, m_mac & m_vi[12], true); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); setInt(10, m_vi[10] + (-1), false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); taken = branchRead(13) != branchRead(0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 19); commit(u, false); }
    if (taken) goto L93;
L86:
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); taken = branchRead(10) != branchRead(0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); commit(u, false); }
    if (taken) goto L49;
L88:
    begin(); kick(m_vi[2]);
    begin();
    begin();
    m_tpc = 91;
    return;
L91:
    begin();
    begin();
    goto L24;
L93:
    begin();
    begin(); storeInt(1, m_vi[14], m_vi[9] + -3);
    goto L86;
L95:
    begin(); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 8, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 9, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 8, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 8, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 8, 3, 12); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 9, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 10, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 9, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 9, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 9, 3, 13); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 12, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 10, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 11, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 10, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 10, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 10, 3, 14); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 13, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 11, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 11, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 11, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 11, 3, 15); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 14, at); } commit(u, false); }
    begin();
    begin();
    begin();
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 15, at); }
    begin();
    begin(); target = m_vi[15];
    begin();
    switch (target) {
    case 5: goto L5;
    default: return;
    }
}

// HDD OSD 0x002A7B40: the S=8 microprogram of the Browser's icon, 123 instructions, its upper and lower halves in order.
template <class A>
void IconVu<A>::program8(int32_t pc) {
    bool taken = false;
    int32_t target = 0;
    switch (pc) {
    case 0: goto L0;
    case 24: goto L24;
    case 91: goto L91;
    default: return;
    }
L0:
    begin(); setInt(1, m_vi[0] + 0, false);
    begin(); setInt(2, m_vi[0] + 4, false);
    begin(); setInt(3, m_vi[0] + 16, false);
    begin(); setInt(15, 5, false);
    begin(); load(15, 31, m_vi[0] + 24);
    goto L95;
L5:
    begin(); setInt(14, m_vi[0] + 32767, false);
    begin(); setInt(14, m_vi[14] + 1, false);
    begin(); setInt(1, m_vi[0] + 8, false);
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 9, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 10, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 11, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 12, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 1, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 2, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 3, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 13, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 14, at); }
    begin();
    begin();
    m_tpc = 24;
    return;
L24:
    begin(); setInt(1, m_top, false);
    begin(); setInt(10, loadInt(m_vi[1], 8), false);
    begin(); setInt(11, m_vi[0] + 32767, false);
    begin(); setInt(10, m_vi[11] & m_vi[10], false);
    begin(); load(15, 19, m_vi[1] + 0);
    begin(); setInt(3, m_vi[1] + 1, false);
    begin(); setInt(2, m_vi[1] + 364, false);
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 17, at); }
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 18, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 15, 13, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 13, 1, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 17, 13, 2, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 17, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 18, 13, 3, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 18, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 15, 14, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 14, 1, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 17, 14, 2, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 18, 14, 3, 20); store(15, 19, m_vi[2] + 0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); setInt(7, m_vi[2] + 2, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); setInt(8, m_vi[2] + 1, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); setInt(9, m_vi[2] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 19); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); commit(u, false); }
L49:
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 3, 20, 2, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 4, 20, 3, 25); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MAX, Second::Lane, 15, 19, 0, 0, 19); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 17, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 29, 30, 0, 26); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 18, at); } commit(u, false); }
    begin();
    begin(); divide(0, 3, 25, 3);
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 9, 19, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 10, 19, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 11, 19, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 12, 19, 3, 19); commit(u, false); }
    begin(); setInt(12, m_vi[0] + 32, false);
    begin();
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 25, 0, 0, 28); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Vf, 14, 22, 19, 0, 19); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Q, 15, 23, 0, 0, 23); commit(u, false); }
    begin();
    begin(); { Fmac u = fmac(Fn::SUB, Second::Vf, 15, 28, 30, 0, 27); commit(u, false); }
    begin(); { Fmac u = ftoi(15, 28, 21, 16); m_i = 0x437f0000u; commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MINI, Second::I, 15, 19, 0, 0, 19); store(15, 23, m_vi[8] + 0); commit(u, false); }
    begin(); setInt(8, m_vi[8] + 3, false);
    begin(); { Fmac u = cross(false, 14, 27, 26, kAcc); move(15, 30, 29); commit(u, false); }
    begin(); { Fmac u = cross(true, 14, 26, 27, 25); store(15, 21, m_vi[9] + 0); commit(u, false); }
    begin(); { Fmac u = ftoi(15, 19, 19, 1); setInt(9, m_vi[9] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 15, 13, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 15, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 13, 1, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 16, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::SUB, Second::Lane, 2, 25, 31, 0, 25); move(15, 29, 28); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 17, 13, 2, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 17, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 18, 13, 3, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 18, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 15, 14, 0, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 21, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 2, 25, 0, 3, 25); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 23, at); } commit(u, true); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 16, 14, 1, kAcc); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); load(15, 22, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 17, 14, 2, kAcc); store(15, 19, m_vi[7] + 0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 18, 14, 3, 20); setInt(7, m_vi[7] + 3, false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 5, 21, 0, kAcc); setInt(13, m_mac & m_vi[12], true); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 21, 1, kAcc); setInt(10, m_vi[10] + (-1), false); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 21, 2, kAcc); taken = branchRead(13) != branchRead(0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 8, 21, 3, 19); commit(u, false); }
    if (taken) goto L93;
L86:
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 1, 20, 0, kAcc); taken = branchRead(10) != branchRead(0); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 2, 20, 1, kAcc); commit(u, false); }
    if (taken) goto L49;
L88:
    begin(); kick(m_vi[2]);
    begin();
    begin();
    m_tpc = 91;
    return;
L91:
    begin();
    begin();
    goto L24;
L93:
    begin();
    begin(); storeInt(1, m_vi[14], m_vi[9] + -3);
    goto L86;
L95:
    begin(); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 8, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 4, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 5, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 6, at); }
    begin(); { const int32_t at = m_vi[1]; setInt(1, at + 1, false); load(15, 7, at); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 8, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 9, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 8, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 8, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 8, 3, 12); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 9, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 10, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 9, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 9, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 9, 3, 13); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 12, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 10, 0, kAcc); { const int32_t at = m_vi[2]; setInt(2, at + 1, false); load(15, 11, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 10, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 10, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 10, 3, 14); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 13, at); } commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MUL, Second::Lane, 15, 4, 11, 0, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 5, 11, 1, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 6, 11, 2, kAcc); commit(u, false); }
    begin(); { Fmac u = fmac(Fn::MADD, Second::Lane, 15, 7, 11, 3, 15); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 14, at); } commit(u, false); }
    begin();
    begin();
    begin();
    begin(); { const int32_t at = m_vi[3]; setInt(3, at + 1, false); store(15, 15, at); }
    begin();
    begin(); target = m_vi[15];
    begin();
    switch (target) {
    case 5: goto L5;
    default: return;
    }
}
