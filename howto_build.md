
次にやること

現状 coder.c / dongle.c / eye.c / utils.c は空です。依存関係の順に進めるのがおすすめ：

1. dongle.c：まず「dongle」という共有資源のデータ構造を定義する（pthread_mutex_t lock, pthread_cond_t cond, 使用中フラグ, cooldown用のタイムスタンプなど）。coderより先に、みんなが取り合う対象を固めておく。
2. coder.c：coderの構造体（番号、隣接する2つのdongleへのポインタ、状態、最後にcompileを始めた時刻など）と、pthread_create に渡すスレッド関数（void *coder_routine(void *arg)）。中で compile→debug→refactor のループを回す。
3. eye.c：monitorスレッド。全coderを定期的に見て回り、burnoutしていないかチェックし、burnoutを検出したらログを出してシミュレーションを止めるフラグを立てる。
4. utils.c：gettimeofday を使ったタイムスタンプ取得関数、ログ出力（mutexで保護されたprintf）などの共通処理。
5. main.c：perser() で得た値を使って dongle配列・coder配列を malloc、初期化、pthread_create で全スレッド起動、pthread_join で回収、free で解放。

依存の向きとしては utils → dongle → coder → eye → main が組みやすい順番です。

---

pthread、何が起きているのか

ここが一番大事なので詳しく説明します。

通常のプログラムは1本の道です。main が上から下に実行され、関数を呼んだら戻ってくるまで待ち、次の行へ進みます。

pthread_create を呼ぶと、これが崩れます。

pthread_create(&tid, NULL, coder_routine, &coder_data);
printf("next line\n");

この2行の実行順は保証されません。OSは新しいを実行する側）をいつ実際にCPUに乗せて動かすか自由に決めます。pthread_create を呼んだ瞬間に新しいスレッドがもう coder_routine の中身を実行し始めているかもしれないし、printf("next line\n")
が先に終わってからかもしれません。マルチコ くことすらあります。

重要なのは、新しいスレッドは元のスレッドと同じメモリ（ヒープ、malloc
した領域）を共有するという点です（スタック  ら、dongleの構造体は mallocでヒープに確保されていて、全coderスレッドが同じアドレスを指すポインタを持っています。つまり「coder 1のスレッド」と「coder 2のスレッド」が同時に同じdongle構造体を読み書きしうる、ということです。

なぜそれが問題か（具体例）

dongleが空いているかどうかを in_use という  もし何も保護せずにこう書くと：

if (dongle->in_use == 0)      // (A) チェック
{
    dongle->in_use = 1;       // (B) 確保
    ...
}

coder1のスレッドが (A) を実行して「空いてる」と判断した直後、CPUが coder2 のスレッドに切り替わり、coder2 も (A) を実行して「空いてる」と判断してしまう可能性があります。両方とも (B) を実行し、両方とも「自分がdongleを取った」と思い込む——これがレースコンディションです。実際には「両手にdongleを持たないとcompileできない」というルールを破ってしまいます。

mutex が解決すること

pthread_mutex_lock(&dongle->lock);
if (dongle->in_use == 0)
{
    dongle->in_use = 1;
    ...
}
pthread_mutex_unlock(&dongle->lock);

pthread_mutex_lock は「今このコードブロックに入れるのは自分だけ」という保証を作ります。もし他のスレッドが既に lock
を持っていたら、lock を呼んだスレッドはそこ 費せず、OSに「起こしてもらうまで眠る」形で待つ）。持っているスレッドが unlock した瞬間に、待っていたスレッドの誰か1つが lock を獲得して続きを実行します。これで (A)→(B) の間に誰も割り込めなくなります。

cond（条件変数）が解決すること

mutexだけだと「dongleが空くまで待つ」ができ 」とわかったら、unlock してまた lockして…と何度もループで確認する＝ビジーウェイトになり、CPUを無駄に食います）。そこで：

pthread_mutex_lock(&dongle->lock);
while (dongle->in_use)
    pthread_cond_wait(&dongle->cond, &dongle->lock);
dongle->in_use = 1;
pthread_mutex_unlock(&dongle->lock);

pthread_cond_wait は「lock を手放して眠る。誰かが signal/broadcast してくれたら、目を覚まして、もう一度自動的に lock を取り直してから戻ってくる」という動きをします。手放すのと眠るのがアトミック（不可分）に行われるのがポイントで、これがないと「手放した瞬間、寝る前」に他のスレッドが signal してしまい、通知を取りこぼす、という別のレースが起きます。

dongleを返す側はこう書きます：

pthread_mutex_lock(&dongle->lock);
dongle->in_use = 0;
pthread_cond_broadcast(&dongle->cond);
pthread_mutex_unlock(&dongle->lock);

broadcast で「待っている全員」を起こし、起きた各スレッドは while ループでもう一度 dongle->in_use
を確認します（起こされても他の誰かに先に取  ず再チェックが必要）。

まとめると

- pthread_create = 「並行に動く別の実行の流行順は不定。
- 共有メモリへのアクセスは、素朴に読み書きすると壊れる（レースコンディション）。
- mutex = 「一度に1人だけ」を保証する鍵。
- cond = 「条件が整うまで、CPUを使わずに眠  ず再チェック。
- pthread_join = 「そのスレッドが終わるまで待って、後片付けする」。呼ばないとリソースが残り続ける。

まずは dongle.c から、この mutex + cond の骨組みを一緒に書いてみますか？


















構造体　＋＠
❯ ほかにおすすめの構造体はある？

はい、あと2つ、むしろ必須に近いものがあります。

1. 共有状態をまとめる t_env（環境／シミュレーション全体の状態）

今の t_coder  ればいけない情
強いて確認するとしたら、norminette（42 Norm チェッカー）を使える環境ならインデントやタブの形式だけ流しておくと安心です。機能的には今の定義で大丈夫です。       
✻ Baked for 24s                                            
❯ ていうかこれらは構造体になる必要があるの？               
いい質問です。結論から言うと、t_coder と t_dongle        は構造体でなけはそこまで厳密ではないですが、この課題の制約下ではやはり構造体にするのが正解です。理由をそれぞれ説明します。       
t_coder — 構造体が必須な理由：pthread_create の制約
                                                         int pthread_cr pthread_attr_t *attr,
                    void *(*start_routine)(void *), void *arg);

pthread_create はスレッド関数に渡せる引数が void *arg      1個だけです。c 左右のdongleへ
                                                           int pthread_cr pthread_attr_t *attr,                                                                   void *), void*arg);                                                    
pthread_create はスレッド関数に渡せる引数が void *arg 1個だけです。coderのスレッド関数は自分のID、左右のdongleへ のポインタなど 引数を渡す仕組みは存在しません。なので「複数の値を1つのポインタにまとめる」＝構造体にする、以外の方法が事実上ありません（配列で渡すという手もなくはないですが、型が揃っていない（IDはint、d ongleはポイン 造体に行き着きます）。                                                  
さらに「グローバル変数は禁止」というルールがあるので、g_co ders[]のようなグローバル配列で共有することもできません。スレッド関数の中から自分のデータにアクセスするには、pthread_create の arg 経由で かありません。

t_dongle — 構造体が必須な理由：mutexはdongleごとに1つ必要

各dongleは独立して取り合われる資源なので、dongleごとに別々
の pthread_mutを持つ必要があります（1つの mutex
で全dongleを保 操作までブロックし合ってしまい、並行性が落ちます）。

これを構造体なしでやろうとすると、pthread_mutex_t locks[n]; pthread_cond_t conds[n]; int in_use[n];
のようなパラレ
- 同じインデックス i を常に対応づけて使う必要があり、ズレるとバグる
- coder側から 配列全体へのポインタ＋インデックスをセットで持ち回る必要があり、単一のポインタで完結しない

構造体にして t_dongle *left_dongle の形にすれば、1個のポインタで「そのdongleのmutex・cond・状
態」全部にアク も書けなくはないですが、バグを埋め込みやすく、この規模のプロジェクトでそれを選ぶ理由がありません。

t_params — こちらは「必須」ではなく「強く推奨」

これは前者2つ createの1引数制限）はありません。理論上は8個のローカル変数を main に置いて、必要な関数に8個ずつ引数で渡していくことも可能です。ただし：
- グローバル変数禁止なので、dongle や coder を初期化する関数、monitorスレッドなど、複数の場所でこれらの値が必要になります
- 8個バラバラの引数を関数呼び出しのたびに順番通り渡すのは、引数の順序を間違えるバグの温床です（time_to_debug と time_to_refactor を入れ替えて渡しても、コンパイラは気づいてくれません）
- 構造体1個・ポインタ1個渡すだけなら、順序ミスが起きようがありません

なので t_params は「なくても書けるが、書かない理由がない」パターンです。

まとめ

┌───────┬───────┬────────────────────────────────────┐
│ 構造  │ 必須  │                理由                │
│  体   │  度   │                                    │
├───────┼───────┼────────────────────────────────────┤
│ t_cod │ 必須oid *     │
│ er    │       │ 1個だけ                            │
├───────┼───────┼────────────────────────────────────┤
│ t_don │ ほぼ/condが要 │
│ gle   │ 必須  │ る                                 │
├───────┼───────┼────────────────────────────────────┤
│ t_par │ 推奨 安全に配 │
│ ams   │       │ りやすくするため                   │
└───────┴───────┴────────────────────────────────────┘

✻ Brewed for 38s

❯ ほかにおすすめ

はい、あと2つ、むしろ必須に近いものがあります。

1. 共有状態をまとめる t_env（環境／シミュレーション全体の状態）

今の t_coder には、他のスレッドと共有しなければいけない情報へのアクセス手段がありません。例えば：

- シミュレーション開始時刻（timestamp_in_ms を計算するのに全スレッドが必要）
- 「burnoutが起きた／規定回数コンパイルし終えた」を示す停止フラグ（monitorがこれを立て、全coderスレッドがこれを見てループを抜ける）
- ログ出力用の mutex（前に話した「1行が混ざらないように」を実現する）
- 全coder・全dongleの配列（monitorが全coderを巡回チェックするために必要）
- t_params（グローバル変数禁止なので、time_to_burnout や dongle_cooldown にどのスレッドからもアクセスできるようにする経路が必要）

これをまとめて t_env のような構造体にし、t_coder に t_env *env; というポインタを1つ持たせれば、coderスレッドはそこか
ら何でも参照で

typedef struct s_env
{
      t_params                params;
      long                    start_time_ms;
      int                 //達成で1になる
      pthread_mutex_t stop_lock;
      pthread_
      t_coder                 *coders;
      t_dongle                *dongles;
}     t_env;

これがないと、「monitorスレッドがどうやって全coderの状態を見るのか」「coderがどうやって time_to_burnout の値を知るのか」が解決できません。前回の「t_params をどう配るか」の話（A案）とも直結していて、t_coder に t_env *env を足せば coder->env->params.time_to_burnout のようにアクセスできます。

2. FIFO/EDFスケジューリング用の優先度キュー（ヒープ）構造体

これは仕様書（Mandatory part, p.12）に明記されている必須要件で、まだ手をつけていない部分です：

▎ You must implement a priority queue (heap) for FIFO/EDF scheduling (no standard library priority queue may be used).

複数のcoderが同じdongleを待っているとき、fifo（到着順）か edf（last_compile_start + time_to_burnout が一番早い者勝ち）で次に誰に渡すかを決める必要があります。これを標準ライブラリなしで自前実装しなければいけません。

typedef struct s_request
{
      t_coder *coder;
      long    arrival_ms;    // FIFO用：待ち行列に入った時
      long    _compile_starttime_to_burnout
}     t_request;

typedef struct s_heap
{
      t_request       **items;
      int                     size;
      int                     capacity;
}     t_heap;

dongle はこのままだと「今誰が使っているか」しかわかりませんが、この t_heap を各 t_dongle に持たせれば「今このdongleを待っている人たち」を優先順位付きで管理できます（このプロジェクトの構造上、1つのdongleを取り合うのは隣接する2人のcoderだけなので、ヒープのサイズは最大2程度と小さいですが、「ヒープを実装する」こと自体が要
件なので、サイできる汎用的な実装にしておくのが安全です）。

3. t_coder に

number_of_compiles_required の判定（「全員が規定回数コンパ
イルしたら終了何回コンパイルしたかを覚えておく必要があります。今の t_coder にはこれがありません：

unsigned int  compiles_done;

---

まとめると、優先度としては


1. t_env（他の
2. t_coder に compiles_done と t_env *env を追加
3. t_heap / t_request（FIFO/EDFの実装に着手するとき）

の順で進めるのがいいと思います。t_env から一緒に書いてみますか？それとも自分でまず書いてみますか？








了解です。ただ1つだけ、この3つの構造体だけで進めると塞がっている穴があります——t_dongle/t_coder からは dongle_cooldown や time_to_burnout に届く経路がありません（前回それらを t_params 側に残す判断をしましたが、t_env を作らない今、参照する手段がまだ無いままです）。

t_env を作らずに解決する最小の追加として、t_coder に t_params *params; を1つだけ足すのがシンプルです。これなら新しい構造体を増やさずに済みます。

typedef struct s_coder
{
      unsigned int    coder_id;
      long                    compile_start;
      t_dongle                *left_dongle;
      t_dongle                *right_dongle;
      t_params                *params;
      pthread_t               thread;
}     t_coder;

main() の中で t_params params = perser(argc, argv); をローカル変数として持ち続け（main は全スレッド join するまで生き続けるのでスコープの心配はない）、各coderの初期化時に &params を渡す形です。dongle側で cooldown を判定する処理（dongle_cooldown を使う関数）は、呼び出す側の coder から値を引数として渡せば済むので、t_dongle 自体に params を持たせる必要は今のところなさそうです。

この1フィールドを足していいですか？ 良ければ次は、この3構造体を使って dongleのリング状配置を組み立てる初期化処理（t_dongle の配列を malloc＋mutex/cond初期化、t_coder の配列を malloc＋左右のdongleポインタを繋ぐ）に進むのが自然な一歩だと思います。



ここまでで「構造の骨組み」（t_parameter/t_dongle/t_coder/t_session とその初期化）ができた状態です。次はこの骨組みに「動き」を入れていく段階です。おすすめの順番はこうです。

0. 今すぐのビルド詰まりを解消（小さい）

- Makefile の SRCS に src/init.c src/dongle.c src/coder.c を追加する
- main.c の session を実際に使う（今はまだ何もしていないので -Werror に引っかかる）

これをやらないと、この先何を書いてもビルドで確認できません。

1. リング状トポロジーの組み立て（init.c の続き）

今 init_coders は left_hand/right_hand を両方 NULL にしているだけです。哲学者の食事のお題なので、N人のcoderとN個のdongleを輪っか状に配置し、各coderの左右に隣接するdongleへのポインタを繋ぐ処理が必要です（coders[i].left_hand = &dongles[i]; coders[i].right_hand = &dongles[(i+1)%N]; のような形）。これは init_param の中、もしくは新しい link_coders_dongles() のような関数で行うのが自然です。

2. utils.c：土台になる共通処理

- gettimeofday を使ったミリ秒タイムスタンプ取得関数
- ログ出力用の printf を1本のmutexで保護する関数（複数スレッドの出力が混ざらないように）

dongle.c/coder.c の両方がこれに依存するので、先に作っておくと後が楽です。

3. dongle.c：dongleの取得・返却ロジック

howto_build.md に書いた mutex + cond の骨組み（pthread_mutex_lock → in_use チェック → pthread_cond_wait／broadcast）を、実際の関数として書き起こす段階です。「dongleを掴む」「dongleを離す」の2関数が中心になります。

4. coder.c：スレッド関数の本体

void *coder_routine(void *arg) を書いて、compile → debug → refactor のループを回します。ここで t_coder に足りていないフィールドが2つ見えてくるはずです：
- pthread_t thread（pthread_join するために main 側が持っておく必要がある）
- compiles_done（規定回数コンパイルしたかの判定に必要）

5. eye.c：監視スレッド

全coderを巡回して「burnoutしていないか」「全員が規定回数コンパイルし終えたか」をチェックし、停止フラグを立てる役目です。ここで t_session に「停止フラグ」「開始時刻」を足す必要が出てくるかもしれません。

6. FIFO/EDFの優先度キュー（課題要件）

howto_build.md にメモしてある通り、標準ライブラリ不使用の自前ヒープ（t_heap/t_request）が課題の必須要件として明記されています。これは3・4がある程度動いてから、「同じdongleを複数coderが待つ」場面で必要になるので、後回しで大丈夫です。

7. main.c の仕上げ

init_param → 全スレッド pthread_create → pthread_join → 後片付け（pthread_mutex_destroy/pthread_cond_destroy/free）まで通す。

---
依存の向きとしては 0 → 1 → 2 → 3 → 4 → 5 → 7、6は3・4の後という順番が組みやすいと思います。次は0（ビルドの詰まり解消）から始めますか、それとも1（リング状トポロジー）から一緒に見ていきますか？

✻ Worked for 35s

❯ リンクリストにするってこと？それだと速度が落ちるんじゃない？

いい質問ですが、リンクリストにする必要はないです。「リング状」というのは概念上の配置（隣同士がぐるっと輪になっている、という関係性）の話で、データ構造としてリンクリストで実装する必要はありません。

実際にはどうなるか

今の設計のまま、t_dongle *dongles と t_coder *coders は普通の配列（malloc で連続領域確保）です。「輪っかにする」というのは、初期化のときに一度だけ、各coderの left_hand/right_hand ポインタにその配列の中の該当要素のアドレスを入れておく、というだけです。

coders[i].left_hand  = &dongles[i];
init_param → 全スレッド pthread_create → pthread_join → 後片付け（pthread_mutex_destroy/pthread_cond_destroy/free）まで通す。

---
依存の向きとしては 0 → 1 → 2 → 3 → 4 → 5 → 7、6は3・4の後という順番が組みやすいと思います。次は0（ビルドの詰まり解消）から始めますか、それとも1（リング状トポロジー）から一緒に見ていきますか？



実はこれ、設計上の自由な選択ではなく、課題の仕様で固定されています。PDF（Codextion.pdf）を確認したところ、こう明記されていました。

▎ There is one dongle between each pair of coders. Therefore, if there are several coders, each coder has a dongle on their left side and a dongle on their right side.

つまり「dongleの数 = coderの数」で、「各coderの左右に固定で1個ずつ隣接するdongleがある」という配置そのものが要件です。プールから適当に2個取る方式にすると、この仕様（哲学者の食事問題の構造そのもの）を満たさなくなってしまいます。

「適当に取る方式の方が速いのでは？」への回答

直感は間違っていません。実際、資源をプール化して早い者勝ちで取れるようにすれば、理論上は待機時間を減らせます。ただこの課題では、それとは別の理由で並行性はもう確保されている設計になっています。

▎ While compiling, they are not debugging nor refactoring; while debugging, they are not compiling nor refactoring; and, of course, while refactoring, they are not compiling nor debugging.

compile以外の時間（debug・refactor）はそもそもdongleを一切必要としないフェーズです。なので「コンパイルしていないcoder」はdongleを持たずに勝手にdebug/refactorを進められます。つまり「暇な人が待たされる」問題は、プール化ではなくフェーズ分割によって既に解決されている、という設計意図です。

輪っか構造が担っているのは「隣り合う2人が同じdongleを取り合うときに、誰が先に取るか」という公平な調停（fifo/edf スケジューラ）の問題であって、「暇な人にどれだけ仕事を回せるか」というスループットの問題ではない、という切り分けです。

なので今回は「輪っか vs プール、どちらが賢いか」を設計判断する場面ではなく、輪っかは仕様として確定していて、その上でどう公平に・デッドロックなく調停するか（dongle_cooldown や fifo/edf）を実装する、というのが次にやることになります。


今の設計のまま、t_dongle *dongles と t_coder *coders は普通の配列（malloc で連続領域確保）です。「輪っかにする」というのは、初期化のときに一度だけ、各coderの left_hand/right_hand ポインタにその配列の中の該当要素のアドレスを入れておく、というだけです。

coders[i].left_hand  = &dongles[i];
coders[i].right_hand = &dongles[(i + 1) % N];

% N の部分が「最後のcoderの右手が最初のdongleに戻る」という輪っかの繋がりを表現しているだけで、これは配列のインデックス計算であって、リンクリストの「次の要素へのポインタを辿る」こととは別物です。

速度面での違い

- リンクリストだった場合：あるdongleにアクセスするには、そこまでノードを1個ずつ辿る必要があり（O(n)）、メモリもバラバラな場所に散らばるのでキャッシュ効率も悪いです。
- 今の設計（配列＋直接ポインタ）：coder->left_hand は初期化時に一度セットしたら、あとはそのポインタを直接デリファレンスするだけ（O(1)）。しかも dongles 配列全体が連続したメモリなので、キャッシュにも乗りやすいです。

しかも今回のトポロジーは実行中に変化しません（隣接関係は最初に決まったら固定）。リンクリストが得意とする「途中への挿入・削除」が必要な場面ではないので、そもそもリンクリストを使う理由がありません。

なので「輪っか」という言葉から連想したリンクリストの心配は不要です。実装は今書いた通り、初期化時に配列の要素同士をポインタで繋ぐだけで済みます。

---

## 関数を書く前に考える手順（dongle.c を例に）

dongle_take / dongle_release を書く前に実際に踏んだ手順を、後から振り返って整理したもの。coder.c や eye.c を書くときも同じ手順で考えると迷いにくいはず。

### 1. 複数スレッドが同時に触る「状態」を全部書き出す

t_dongle でいうと、書き換わる可能性があるのは `used` と `released_time` の2つだけ。`dongle_id` は初期化後変わらないし、`parameter` は読むだけなので、mutexで守るべき対象からは外れる。「構造体のフィールド全部」ではなく「本当に書き換わるもの」だけをまず絞り込む。

### 2. 「安全に使える条件」を平易な日本語で1文にする

「`used` が0、かつ `released_time` から `dongle_cooldown` ミリ秒経過している」
→ これがそのまま while ループの継続条件（の否定）になる。ここが曖昧なまま実装に入ると、ループ条件がズレる。

### 3. 状態変化を「通知される変化」と「通知されない変化」に分類する

- 他スレッドが能動的に変える変化（`used`: 1→0、release時に起きる）→ 変えた側が signal/broadcast で知らせられる → `cond_wait` で待てる
- 誰のアクションでもなく、時間経過だけで起きる変化（cooldownが明ける）→ 誰も知らせてくれない → `cond_timedwait` で自分から起きて再チェックする必要がある

ここを区別せずに全部 `cond_wait` にすると、「returnはされたけどcooldownが残っている」ケースで永遠に起きられなくなるバグになる（最初この罠にはまりかけた）。

### 4. 使っていい関数を確認する

課題PDFの許可関数リストと照合する。今回は `clock_gettime` が載っておらず使えないと判明し、`gettimeofday` ベースの `codexion_clock()` から自分で絶対時刻の `struct timespec` を組み立てる（`ms_to_timespec`）必要が出た。実装に入る前にここを確認しておかないと、後から書き直しになる。

### 5. ロック〜アンロックの流れを日本語の疑似コードで先に書く

実際のCコードを書く前に、こういう形で流れだけ書き出す。

```
lock
while (安全に使える条件を満たさない)
    条件が「used」由来なら cond_wait
    条件が「cooldown」由来なら cond_timedwait(残り時間)
used = 1
unlock
```

これを先に書いてからCに翻訳すると、ロジックの抜け（今回でいう timedwait の必要性）に気づきやすい。

### 6. 関数のシグネチャを決める

- ブロッキングにするか？ → `dongle_take` は条件が揃うまで戻らない設計にした
- 返り値に意味を持たせるか？ → `dongle_take` は待ち続けるだけで失敗しないので、`int` の返り値はほぼ形式的（常に1）。素直に `void` でもよかったかもしれない、というのは残っている検討点。

### 7. 返す側が「何を書き換えて、誰に何を伝えるか」を決める

`dongle_release` は `used=0`・`released_time=now` をセットしてから `broadcast` する。`signal` ではなく `broadcast` を選んだ理由は、起こす1人をOSのスケジューリング任せにすると `fifo`/`edf` の公平性を保証できないから。全員を起こして、各自が while ループで「自分は本当に取れる番か」を再チェックする設計にすることで、「誰が取るべきか」を自分たちのロジックで決められるようにしている。












確認できました。以前のメモにあったバグの多くは修正済みでした（t_session実装済み、セミコロン修正済み、ヘッダー名も正しい）。現時点でコード全体を見渡した結果、改善が必要な点は以下の通りです（修正はせず、リストのみ提示します）。

コンパイルが通らない/確実に落ちる問題

- src/eye.c is_all_coder_done：t_session settion（値渡し・タイポ）を受け取る宣言なのに、呼び出し側eying_onではt_session *ポインタをそのまま渡している（型不一致）。さらに関数本体が空でreturnがない（int型を返す関数なのに未定義動作）。
- 同じ関数内のsession->reached_num_compile = 1;— t_session構造体にそのメンバーは存在しない（includes/codexion.h参照）。eye.cはまだ書きかけ状態に見える。

未定義動作・バグ

- t_coder.conditionが初期化されていない：init_codersではpthread_cond_initが呼ばれておらず（dongle側だけinit_donglesで初期化）、しかしmain.cのstart_end_session終了処理でpthread_cond_destroy(&session->coders[i].condition)を呼んでいる → 未初期化のconditionを破棄する未定義動作。今のところcoder->condition自体どこにも使われていない（デッドフィールドの可能性）。
- coder->last_compiled / compile_count を、所有スレッド（coder_workflow）が無同期で書き込み、監視スレッド（is_he_burnedout）やキュー登録時（enqueue）に無同期で読んでいる — データレース（実害は出にくいが規格上は未定義）。

未使用・デッドコード

- heap.cのqueue_removeはヘッダーに宣言・定義されているがどこからも呼ばれていない。
- is_all_coder_doneが未実装のままeying_onの無限ループに組み込まれているので、監視スレッドは「全員コンパイル完了」の判定ができず、coder_workflowが全員終わってもeying_onが終了しない設計になっている（pthread_join(monitor_thread, NULL)で永久に止まる想定）。

Git管理まわり

- .gitignoreが存在せず、ビルド成果物のcodexionバイナリがそのままコミットされている（現在の変更で削除扱いになっているのはそのため）。*.oや実行ファイルを無視リストに追加すべき。

細かいスタイル/一貫性

- src/main.cで#include "codexion.h"が2回書かれている（重複）。
- heap.cの引数名schedularは一貫してタイポ（構造体側はscheduler）。
- perser.cのエラーメッセージが一部\nなし（error_num_parameter, num_coders）で他と不揃い。is_fifo_edfのメッセージも引用符の閉じ忘れ（'fifo or 'edf）。
- Makefileの.PHONYにbonusとhelpがあるが対応するルールが未定義（実行しても何も起きない）。

これらは修正せず、確認のみ行いました。次に着手する際に必要ならお知らせください。