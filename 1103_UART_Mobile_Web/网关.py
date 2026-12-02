# -*- coding: utf-8 -*-
r"""
串口到网络的网关
===========================================================
开发板(USART1) → 板载 USB 串口 → 本程序 → HTTP → 手机/电脑浏览器

职责：
  1. 独占打开串口，逐行读，验校验后更新内存缓存（不落盘）
  2. 缓存最新有效样本 + 接收时刻 + 最多 180 点历史
  3. 提供 HTTP 服务：网页、/api/latest、/api/settime
  4. 网页每秒来取缓存，绝不因为网页访问而去重开串口或重新采样

启动：D:\python\python.exe 网关.py
"""

import json
import os
import re
import sys
import threading
import time
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import serial

try:
    sys.stdout.reconfigure(encoding='utf-8')
    sys.stderr.reconfigure(encoding='utf-8')
except Exception:
    pass

# ---------------------------------------------------------------- 配置
CHUANKOU = os.environ.get('GW_COM', 'COM3')
BOTE_LV = 115200
DUAN_KOU = 8000
LISHI_ZUIDA = 180          # 历史最多 180 个点
GUOQI_MIAO = 7.0           # 超过这么多秒没有有效样本就算过期
JIAOSHI_CHAOSHI = 3.0      # 校时命令等回执的超时
GENMULU = os.path.dirname(os.path.abspath(__file__))
WANGYE = os.path.join(GENMULU, '网页.html')

suo = threading.Lock()

zhuangtai = {
    'lianjie': False,           # 串口是否打开成功
    'zuihou': None,             # 最新样本
    'lishi': [],                # [{ts, t, h}]
    'youxiao_shike': 0.0,       # 最后一次有效样本的本机时间
    'shoudao_shike': 0.0,       # 最后一次收到任意合法 ENV 的时刻
    'cuowu': None,              # 最近一条 ERR
    'zong_shu': 0,              # 收到过多少帧 ENV
    'chonglian': 0,             # 串口重连次数
}

dai_fa_dui = []                 # [(id, 命令行)]
jiaoshi_jieguo = {}             # id -> {state,result,device_time,ts}
xia_yi_ge_id = [1]


# ---------------------------------------------------------------- 工具
def suan_xiao_yan(s):
    x = 0
    for b in s.encode('ascii'):
        x ^= b
    return x


def bao_zhuang(neirong):
    """给命令补 '*XX' 和 CRLF"""
    return (neirong + '*' + '%02X' % suan_xiao_yan(neirong) + '\r\n').encode('ascii')


def yan_zheng(hang):
    """拆出 '*XX' 并验证，返回 (正文, 是否通过)"""
    if '*' not in hang:
        return hang, False
    zhengwen, jiewei = hang.rsplit('*', 1)
    jiewei = jiewei.strip()
    if len(jiewei) != 2:
        return zhengwen, False
    try:
        return zhengwen, int(jiewei, 16) == suan_xiao_yan(zhengwen)
    except ValueError:
        return zhengwen, False


# ---------------------------------------------------------------- 串口线程
def chuan_kou_xian_cheng():
    while True:
        try:
            ser = serial.Serial(CHUANKOU, BOTE_LV, timeout=0.4)
        except Exception as e:
            with suo:
                zhuangtai['lianjie'] = False
                zhuangtai['cuowu'] = '串口打不开：%s' % e
            time.sleep(2)
            continue

        with suo:
            zhuangtai['lianjie'] = True
            zhuangtai['chonglian'] += 1
        print('[网关] 串口 %s 已打开' % CHUANKOU)

        try:
            while True:
                # 有命令就先发，不等数据
                while True:
                    with suo:
                        if not dai_fa_dui:
                            break
                        ming_ling_id, ming_ling = dai_fa_dui.pop(0)
                    try:
                        ser.write(bao_zhuang(ming_ling))
                        print('[网关] → 开发板 %s' % ming_ling)
                    except Exception as e:
                        print('[网关] 发送失败：%s' % e)

                line = ser.readline()
                if not line:
                    continue

                try:
                    hang = line.decode('ascii', 'ignore').strip()
                except Exception:
                    continue
                if hang:
                    chu_li_hang(hang)

        except Exception as e:
            print('[网关] 串口异常：%s' % e)
        finally:
            try:
                ser.close()
            except Exception:
                pass
            with suo:
                zhuangtai['lianjie'] = False
            print('[网关] 串口断开，2 秒后重连')
            time.sleep(2)


def chu_li_hang(hang):
    zhengwen, tongguo = yan_zheng(hang)
    if not tongguo:
        return                                   # 坏帧直接丢，绝不让它污染缓存

    # ---- ENV：每 2 秒一帧，温湿度 + 状态 ----
    mo = re.match(r'^ENV,(\d+),(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}),'
                  r'([\d.]+),([\d.]+),(OK|ERR)(?:,(\d+))?$', zhengwen)
    if mo:
        yuan = {
            'seq': int(mo.group(1)),
            'device_time': mo.group(2),
            'temp': float(mo.group(3)),
            'humi': float(mo.group(4)),
            'sensor': mo.group(5),
            'err': mo.group(6) or '00',
        }
        xianzai = time.time()
        with suo:
            zhuangtai['zuihou'] = yuan
            zhuangtai['shoudao_shike'] = xianzai
            zhuangtai['zong_shu'] += 1
            if yuan['sensor'] == 'OK':
                zhuangtai['youxiao_shike'] = xianzai
                zhuangtai['lishi'].append({
                    'ts': round(xianzai, 3),
                    't': yuan['temp'],
                    'h': yuan['humi'],
                })
                if len(zhuangtai['lishi']) > LISHI_ZUIDA:
                    zhuangtai['lishi'].pop(0)
        return

    # ---- ACK：命令回执 ----
    mo = re.match(r'^ACK,([A-Za-z]+),([A-Za-z:]+),(\d+)$', zhengwen)
    if mo:
        ming_ling, jie_guo, xu_hao = mo.group(1), mo.group(2), int(mo.group(3))
        with suo:
            ji = jiaoshi_jieguo.setdefault(xu_hao, {'state': 'PENDING', 'ts': time.time()})
            ji['result'] = jie_guo
            ji['state'] = 'DONE' if jie_guo == 'OK' else 'FAILED'
            ji['ack_ts'] = time.time()
        print('[网关] ← ACK %s %s #%d' % (ming_ling, jie_guo, xu_hao))
        return

    # ---- TIME：校时后开发板回报自己的时间 ----
    mo = re.match(r'^TIME,(\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}),(\d+)$', zhengwen)
    if mo:
        she_bei_shijian, xu_hao = mo.group(1), int(mo.group(2))
        with suo:
            ji = jiaoshi_jieguo.setdefault(xu_hao, {'state': 'PENDING', 'ts': time.time()})
            ji['device_time'] = she_bei_shijian
            ji['time_ts'] = time.time()
        print('[网关] ← TIME %s #%d' % (she_bei_shijian, xu_hao))
        return

    # ---- ERR：传感器错误事件 ----
    mo = re.match(r'^ERR,(\d+),(.+)$', zhengwen)
    if mo:
        with suo:
            zhuangtai['cuowu'] = {'code': mo.group(1), 'msg': mo.group(2),
                                  'ts': time.time()}
        print('[网关] ← ERR %s %s' % (mo.group(1), mo.group(2)))
        return


# ---------------------------------------------------------------- 状态汇总
def qu_latest():
    xianzai = time.time()
    with suo:
        zuihou = dict(zhuangtai['zuihou']) if zhuangtai['zuihou'] else None
        lishi = list(zhuangtai['lishi'])
        youxiao = zhuangtai['youxiao_shike']
        shoudao = zhuangtai['shoudao_shike']
        lianjie = zhuangtai['lianjie']
        cuowu = dict(zhuangtai['cuowu']) if zhuangtai['cuowu'] else None
        zong_shu = zhuangtai['zong_shu']

    age = (xianzai - youxiao) if youxiao > 0 else None

    # 四态互斥：断开 → 过期 → 传感器异常 → 正常
    if not lianjie:
        zt = 'OFFLINE'
    elif zuihou is None:
        zt = 'WAITING'
    elif age is not None and age > GUOQI_MIAO:
        zt = 'STALE'
    elif zuihou['sensor'] != 'OK':
        zt = 'SENSOR_ERR'
    else:
        zt = 'OK'

    return {
        'state': zt,
        'serial_open': lianjie,
        'age': round(age, 1) if age is not None else None,
        'sample': zuihou,
        'history': lishi,
        'recv_at': datetime.fromtimestamp(shoudao).strftime('%H:%M:%S') if shoudao > 0 else None,
        'error': cuowu,
        'frames': zong_shu,
        'expire_after': GUOQI_MIAO,
        'history_max': LISHI_ZUIDA,
    }


# ---------------------------------------------------------------- HTTP
class ChuLi(BaseHTTPRequestHandler):
    server_version = 'STM32Gateway/1.0'

    def log_message(self, fmt, *args):
        pass                                   # 静音，避免每秒一行刷屏

    def _fa(self, code, body, ctype='application/json; charset=utf-8'):
        yu = body.encode('utf-8') if isinstance(body, str) else body
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(yu)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        try:
            self.wfile.write(yu)
        except Exception:
            pass

    def do_GET(self):
        lu = self.path.split('?')[0]

        if lu in ('/', '/index.html'):
            try:
                with open(WANGYE, 'r', encoding='utf-8') as f:
                    self._fa(200, f.read(), 'text/html; charset=utf-8')
            except Exception as e:
                self._fa(500, '读不到 网页.html：%s' % e, 'text/plain; charset=utf-8')
            return

        if lu == '/api/latest':
            self._fa(200, json.dumps(qu_latest(), ensure_ascii=False))
            return

        mo = re.match(r'^/api/settime/(\d+)$', lu)
        if mo:
            xu_hao = int(mo.group(1))
            with suo:
                ji = jiaoshi_jieguo.get(xu_hao)
                if ji is None:
                    zt = {'state': 'UNKNOWN'}
                else:
                    zt = dict(ji)
                    if zt['state'] == 'PENDING' and (time.time() - zt['ts']) > JIAOSHI_CHAOSHI:
                        zt['state'] = 'TIMEOUT'
            self._fa(200, json.dumps(zt, ensure_ascii=False))
            return

        self._fa(404, json.dumps({'error': 'not found'}, ensure_ascii=False))

    def do_POST(self):
        if self.path.split('?')[0] != '/api/settime':
            self._fa(404, json.dumps({'error': 'not found'}, ensure_ascii=False))
            return

        xianzai = datetime.now()                 # 用电脑本地时间，不猜
        with suo:
            xu_hao = xia_yi_ge_id[0]
            xia_yi_ge_id[0] += 1
            jiaoshi_jieguo[xu_hao] = {'state': 'PENDING', 'ts': time.time(),
                                      'requested': xianzai.strftime('%Y-%m-%d %H:%M:%S')}
            dai_fa_dui.append((xu_hao, 'SETTIME,' + xianzai.strftime('%Y%m%d%H%M%S') + ',' + str(xu_hao)))

        # 202 = 已排队，不代表成功；结果要等开发板 ACK/TIME
        self._fa(202, json.dumps({'id': xu_hao, 'state': 'QUEUED',
                                  'requested': xianzai.strftime('%Y-%m-%d %H:%M:%S')},
                                 ensure_ascii=False))


def zhu():
    print('=' * 60)
    print(' STM32 串口网关')
    print(' 串口 %s @ %d    HTTP 0.0.0.0:%d' % (CHUANKOU, BOTE_LV, DUAN_KOU))
    print(' 网页文件 %s' % WANGYE)
    print('=' * 60)
    print(' 本机访问：http://127.0.0.1:%d' % DUAN_KOU)
    print(' 手机访问：http://<本机局域网IP>:%d' % DUAN_KOU)
    print('=' * 60)

    threading.Thread(target=chuan_kou_xian_cheng, daemon=True).start()

    fu_wu = ThreadingHTTPServer(('0.0.0.0', DUAN_KOU), ChuLi)
    print('[网关] HTTP 服务已启动，Ctrl+C 退出')
    try:
        fu_wu.serve_forever()
    except KeyboardInterrupt:
        print('\n[网关] 已停止')


if __name__ == '__main__':
    zhu()
