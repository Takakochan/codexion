# 許可関数リファレンス

Codexion で使用が許可されている external function 一覧の解説。各関数について、シグネチャ・ヘッダ・目的・戻り値・このプロジェクトでの使い方を記載する。

---

## スレッド生成・待機

### pthread_create

```c
int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                    void *(*start_routine)(void *), void *arg);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: 新しいスレッドを1つ生成し、即座に `start_routine` の実行を開始する。
- **引数**:
  - `thread`: 生成したスレッドのIDを書き込む出力先。
  - `attr`: スレッド属性。通常は `NULL`（デフォルト属性）でよい。
  - `start_routine`: スレッドのエントリポイント関数（`void *` を引数に取り `void *` を返す）。
  - `arg`: `start_routine` に渡す引数。構造体へのポインタを渡すのが定石。
- **戻り値**: 成功時 `0`、失敗時エラー番号（`errno` ではない点に注意）。
- **このプロジェクトでの使い方**: coder の数だけスレッドを生成する。各 coder は自分の番号や共有状態へのポインタを持った構造体を `arg` として受け取る。

```c
for (i = 0; i < number_of_coders; i++)
    pthread_create(&threads[i], NULL, coder_routine, &coders[i]);
```

- **注意点**: `arg` に渡す構造体はスレッドが動いている間ずっと有効でなければならない（ループ変数のアドレスなどをそのまま渡すと危険）。監視用スレッド（monitor）も同様に `pthread_create` で作る。

---

### pthread_join

```c
int pthread_join(pthread_t thread, void **retval);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: 指定したスレッドが終了するまで呼び出し元をブロックし、終了後にリソースを回収する（デタッチしない限り必須）。
- **引数**:
  - `thread`: 待ちたいスレッドのID。
  - `retval`: スレッドの戻り値を受け取るポインタ。不要なら `NULL`。
- **戻り値**: 成功時 `0`。
- **このプロジェクトでの使い方**: シミュレーションが終了条件（burnout または全員が規定回数コンパイル完了）を満たしたら、`main` で生成した全 coder スレッドと monitor スレッドを `pthread_join` で回収してからプログラムを終了する。

```c
for (i = 0; i < number_of_coders; i++)
    pthread_join(threads[i], NULL);
pthread_join(monitor_thread, NULL);
```

- **注意点**: `join` し忘れるとリソースリークになる（norm違反ではないが「メモリリーク禁止」の趣旨に反する）。

---

## Mutex（排他制御）

### pthread_mutex_init

```c
int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: mutex を初期化する。使用前に必ず呼ぶ。
- **引数**: `attr` は通常 `NULL`（デフォルト属性）。
- **戻り値**: 成功時 `0`。
- **このプロジェクトでの使い方**: 各 dongle の状態（使用中か／誰が持っているか）を保護する mutex、ログ出力を保護する mutex、共有カウンタ（例: `compiles_done`）を保護する mutex などを初期化する。

```c
pthread_mutex_init(&dongle->lock, NULL);
pthread_mutex_init(&log_lock, NULL);
```

---

### pthread_mutex_lock / pthread_mutex_unlock

```c
int pthread_mutex_lock(pthread_mutex_t *mutex);
int pthread_mutex_unlock(pthread_mutex_t *mutex);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: `lock` はクリティカルセクションへの排他的アクセスを獲得する（他のスレッドが保持中ならブロックして待つ）。`unlock` は解放する。
- **このプロジェクトでの使い方**: dongle を取る／返す処理、ログ出力（`X has taken a dongle` など）、共有状態（コンパイル回数カウンタなど）の読み書きは必ず `lock`〜`unlock` で挟む。

```c
pthread_mutex_lock(&log_lock);
printf("%ld %d is compiling\n", timestamp, coder_id);
pthread_mutex_unlock(&log_lock);
```

- **注意点**: `lock` した後は必ず対応する `unlock` を通ること。`exit()` や `return` で `unlock` を飛ばすとデッドロックの原因になる。lock を持ったまま別の lock を待つ「lock 順序の不一致」は典型的なデッドロックパターンなので、複数の dongle を取る際は常に同じ順序（例: 左→右）でロックする。

---

### pthread_mutex_destroy

```c
int pthread_mutex_destroy(pthread_mutex_t *mutex);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: 使い終わった mutex を破棄し、内部リソースを解放する。
- **このプロジェクトでの使い方**: シミュレーション終了後、`main` で全ての mutex（各 dongle 分、ログ用、カウンタ用など）を破棄してから `free` する。

```c
pthread_mutex_destroy(&dongle->lock);
```

- **注意点**: `lock` されたままの mutex を `destroy` すると未定義動作。全スレッドを `join` し終えてから呼ぶこと。

---

## 条件変数（Condition Variable）

### pthread_cond_init

```c
int pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: 条件変数を初期化する。`attr` は通常 `NULL`。
- **このプロジェクトでの使い方**: dongle が空くのを待つ coder のための待ち行列を実装する際に使う（mutex とペアで使用）。

---

### pthread_cond_wait

```c
int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: 指定した mutex を**アトミックに解放しつつ**、条件変数にシグナルが来るまでスレッドを休止させる。シグナルを受けて起きるときは自動的に mutex を再取得してから戻る。
- **このプロジェクトでの使い方**: dongle が使用中で獲得できない coder が、他の coder がそれを返却する（`pthread_cond_signal`/`broadcast` される）まで待つ。

```c
pthread_mutex_lock(&dongle->lock);
while (dongle->in_use)
    pthread_cond_wait(&dongle->cond, &dongle->lock);
dongle->in_use = 1;
pthread_mutex_unlock(&dongle->lock);
```

- **注意点**: 必ず `while` ループで条件を再チェックすること（spurious wakeup 対策。1回シグナルされても本当に条件を満たしたとは限らない）。

---

### pthread_cond_timedwait

```c
int pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex,
                            const struct timespec *abstime);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: `pthread_cond_wait` の「タイムアウト付き」版。`abstime`（絶対時刻）まで待っても signal が来なければ `ETIMEDOUT` を返して戻ってくる。
- **このプロジェクトでの使い方**: monitor スレッドや coder が「burnout の締め切りまで待つが、期限が来たら自分でチェックしに戻る」という動きを実装するのに向いている。dongle の cooldown 経過待ちにも応用できる。

```c
struct timespec ts;
clock_gettime(CLOCK_REALTIME, &ts); // 代わりに gettimeofday から変換してもよい
ts.tv_sec += 0;
ts.tv_nsec += remaining_ms * 1000000;
int ret = pthread_cond_timedwait(&cond, &mutex, &ts);
if (ret == ETIMEDOUT)
    // 期限切れ処理（burnoutチェックなど）
```

- **注意点**: `abstime` は「今から何ms後」ではなく**絶対時刻**を指定する必要がある点に注意。`gettimeofday` の結果を `timespec` に変換して使う。

---

### pthread_cond_signal / pthread_cond_broadcast

```c
int pthread_cond_signal(pthread_cond_t *cond);
int pthread_cond_broadcast(pthread_cond_t *cond);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: `signal` は待っているスレッドのうち**1つだけ**を起こす。`broadcast` は待っている**全スレッド**を起こす。
- **このプロジェクトでの使い方**: coder が dongle を返却したら、それを待っている可能性のある他の coder に知らせるために呼ぶ。FIFO/EDF スケジューラで「次に誰に渡すか」を明確に制御したい場合は `broadcast` で全員を起こし、各スレッドが自分の順番かどうかを条件式で再確認する設計が安全。

```c
pthread_mutex_lock(&dongle->lock);
dongle->in_use = 0;
pthread_cond_broadcast(&dongle->cond);
pthread_mutex_unlock(&dongle->lock);
```

- **注意点**: シグナルは mutex を持った状態で呼んでも呼ばなくても良いが、持った状態で呼ぶ方が一般的で安全（他スレッドが条件を見る前に状態が変わってしまうレースを防げる）。

---

### pthread_cond_destroy

```c
int pthread_cond_destroy(pthread_cond_t *cond);
```

- **ヘッダ**: `<pthread.h>`
- **目的**: 条件変数を破棄する。`pthread_mutex_destroy` と同様、誰も待っていない状態でのみ呼ぶこと。
- **このプロジェクトでの使い方**: シミュレーション終了時に、各 dongle に紐づく条件変数を破棄する。

---

## 時間関連

### gettimeofday

```c
int gettimeofday(struct timeval *tv, struct timezone *tz);
```

- **ヘッダ**: `<sys/time.h>`
- **目的**: 現在時刻を秒＋マイクロ秒で取得する。
- **引数**: `tz` は非推奨のため常に `NULL` を渡す。
- **戻り値**: 成功時 `0`。
- **このプロジェクトでの使い方**: シミュレーション開始時刻を記録し、以降のログでは「開始からの経過ミリ秒」（`timestamp_in_ms`）を計算するのに使う。burnout の締め切り判定にも必須。

```c
long get_timestamp_ms(struct timeval *start)
{
    struct timeval now;

    gettimeofday(&now, NULL);
    return ((now.tv_sec - start->tv_sec) * 1000
            + (now.tv_usec - start->tv_usec) / 1000);
}
```

- **注意点**: `time_to_burnout` 内に確実にコンパイルを開始できているかの判定など、ミリ秒精度の要件（10ms以内表示）に直結する重要な関数。頻繁に呼ぶ場合はオーバーヘッドも考慮する。

---

### usleep

```c
int usleep(useconds_t usec);
```

- **ヘッダ**: `<unistd.h>`
- **目的**: 指定したマイクロ秒だけ現在のスレッドをスリープさせる。
- **このプロジェクトでの使い方**: monitor スレッドがビジーループで burnout チェックし続けると CPU を無駄に消費するため、チェックの合間に短時間（例: 1ms = `usleep(1000)`）スリープを入れる。ただし精度要件（10ms以内）を守れる範囲の短い間隔にすること。

```c
while (!simulation_over)
{
    check_all_coders_for_burnout();
    usleep(1000);
}
```

- **注意点**: `usleep` はスリープ時間の**下限**を保証するだけで、OSのスケジューリング次第で実際にはそれより長く眠ることがある。10ms精度が必要な監視ループでは、あまり長い間隔を指定しないよう注意。

---

## 低レベル出力

### write

```c
ssize_t write(int fd, const void *buf, size_t count);
```

- **ヘッダ**: `<unistd.h>`
- **目的**: ファイルディスクリプタに直接バイト列を書き込む、libc のバッファリングを一切経由しないシステムコール。
- **このプロジェクトでの使い方**: burnout メッセージのように「10ms以内に確実に表示されること」が要求されるログに使う。`printf`/`fprintf` は内部でバッファリングされる可能性があるため、確実性を求める箇所では `write(STDOUT_FILENO, buf, len)` の形で使う（このプロジェクトでは `snprintf` が許可関数に含まれないため、出力する文字列は自作の整数→文字列変換関数などで組み立てる必要がある）。

```c
write(STDOUT_FILENO, msg, msg_len);
```

- **注意点**: `write` は要求したバイト数より少なく書き込んで返ってくる可能性がある（今回のような短いログ行では実務上まず起きないが、戻り値を無視しないのが本来の作法）。

---

## メモリ

### malloc

```c
void *malloc(size_t size);
```

- **ヘッダ**: `<stdlib.h>`
- **目的**: ヒープ上に指定バイト数の未初期化メモリを確保する。
- **戻り値**: 成功時は確保した領域へのポインタ、失敗時は `NULL`。
- **このプロジェクトでの使い方**: coder の数だけ動的に確保する構造体配列（`coder_t *coders = malloc(sizeof(coder_t) * n)`）、dongle 配列、スレッドID配列など、実行時に決まるサイズのデータに使う。
- **注意点**: 戻り値の `NULL` チェックを忘れないこと。確保した分は必ず `free` すること（メモリリーク禁止）。

---

### free

```c
void free(void *ptr);
```

- **ヘッダ**: `<stdlib.h>`
- **目的**: `malloc` などで確保したメモリを解放する。
- **このプロジェクトでの使い方**: シミュレーション終了処理（全スレッド `join` 後、mutex/cond `destroy` 後）で、確保した構造体配列などをすべて解放する。
- **注意点**: 一度 `free` したポインタを再度使わない（use-after-free）、二重 `free` をしないよう注意。`NULL` を渡しても安全（no-op）。

---

## 文字列・出力

### printf / fprintf

```c
int printf(const char *format, ...);
int fprintf(FILE *stream, const char *format, ...);
```

- **ヘッダ**: `<stdio.h>`
- **目的**: `printf` は標準出力に、`fprintf` は指定したストリーム（`stdout`／`stderr`／任意の `FILE *`）にフォーマット済み文字列を出力する。
- **このプロジェクトでの使い方**:
  - 通常の状態遷移ログ（`X has taken a dongle` / `is compiling` / `is debugging` / `is refactoring`）は `printf` で `stdout` に出す。
  - エラーメッセージ（引数不正など）は `fprintf(stderr, ...)` で出す。
  - ログは複数スレッドから呼ばれるため、必ず専用の mutex で `lock`〜`unlock` して1行が他のログと混ざらないようにする（"A displayed state message should not be mixed up with another message" の要件）。

```c
pthread_mutex_lock(&log_lock);
printf("%ld %d is debugging\n", timestamp, coder_id);
pthread_mutex_unlock(&log_lock);
```

- **注意点**: `stdout` はバッファリングされる場合があるため、厳密なタイミング保証（burnoutの10ms要件）が必要な箇所では `write` の使用を検討する。

---

### strcmp

```c
int strcmp(const char *s1, const char *s2);
```

- **ヘッダ**: `<string.h>`
- **目的**: 2つの文字列を辞書順に比較する。等しければ `0`、異なれば非ゼロを返す。
- **このプロジェクトでの使い方**: `scheduler` 引数が `"fifo"` か `"edf"` かを判定する。

```c
if (strcmp(arg, "fifo") == 0 || strcmp(arg, "edf") == 0)
```

- **注意点**: `==` では文字列の中身ではなくポインタの値を比較してしまうため、文字列比較には必ず `strcmp` を使うこと。

---

### strlen

```c
size_t strlen(const char *s);
```

- **ヘッダ**: `<string.h>`
- **目的**: NUL終端文字列の長さ（終端文字を含まない）を返す。
- **このプロジェクトでの使い方**: `write` に渡すバイト数を求めるとき（自作の文字列組み立て関数の後、`write(fd, buf, strlen(buf))` のように）や、引数文字列の長さチェックに使う。
- **注意点**: `O(n)` の走査なので、同じ文字列に対して何度も呼ばず、必要なら長さを変数に保持しておく。

---

## 数値変換・初期化

### atoi

```c
int atoi(const char *str);
```

- **ヘッダ**: `<stdlib.h>`
- **目的**: 文字列を `int` に変換する。
- **このプロジェクトでの使い方**: `number_of_coders`、`time_to_burnout` などのコマンドライン引数を数値に変換する。

```c
int number_of_coders = atoi(argv[1]);
```

- **注意点**: `atoi` は不正な文字列（`"abc"` など）に対してもエラーを返さず黙って `0` を返す。そのため `atoi` を呼ぶ**前に**必ず `is_valid_num` のような自作関数で文字列が正しい数値表現かを検証する必要がある（このプロジェクトの `perser.c` で行っている通り）。オーバーフローの検出もしないので、極端に大きい数値の扱いにも注意。

---

### memset

```c
void *memset(void *s, int c, size_t n);
```

- **ヘッダ**: `<string.h>`
- **目的**: メモリ領域の先頭 `n` バイトを指定したバイト値 `c` で埋める。
- **このプロジェクトでの使い方**: `malloc` で確保した構造体（coder構造体、dongle構造体など）を使う前にゼロクリアして、未初期化フィールドによるバグを防ぐ。

```c
coder_t *coders = malloc(sizeof(coder_t) * n);
memset(coders, 0, sizeof(coder_t) * n);
```

- **注意点**: ポインタ型フィールドを `memset(..., 0, ...)` すると `NULL` 相当になるので初期化用途に便利だが、構造体に mutex/cond を含む場合、`memset` だけでは正しい初期状態にならない（別途 `pthread_mutex_init`/`pthread_cond_init` が必要）。
