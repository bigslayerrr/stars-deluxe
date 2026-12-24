Translated from FAQ.md for Stars Deluxe 0.1.0-beta.35

# Perguntas frequentes e solução de problemas do Stars Deluxe

O Stars Deluxe é um projeto de fã gratuito e não oficial: um emulador de 3DS modificado, baseado no
Azahar, que roda a sua própria cópia de Pokémon Ultra Sun em uma única tela 16:9, com os menus
redesenhados em HD. Ele roda no Android, em Macs com Apple silicon, no Windows (versão da comunidade
feita pelo HXW) e no iPhone / iPad (versão da comunidade feita pelo goldn3). Estas são as perguntas
que os jogadores mais fazem nos canais de ajuda do Discord, com respostas curtas. Os passos
completos de configuração estão em [PLAYING.pt-BR.md](PLAYING.pt-BR.md); quando esta página e o
PLAYING.pt-BR.md não concordarem, vale o PLAYING.pt-BR.md.

## 1. Conseguindo os arquivos

**O Stars Deluxe vem com o jogo?**
Não. O Stars Deluxe não contém nenhum arquivo do jogo e nunca fornece arquivos do jogo nem links
para eles. Você precisa da sua própria cópia de **Pokémon Ultra Sun (USA)** e da **atualização
v1.2** dela, ambas extraídas (dump) e descriptografadas do seu próprio 3DS. Só podemos ajudar com
arquivos que você mesmo extraiu.

**Como eu consigo o meu jogo e a atualização v1.2?**
Faça o dump deles no seu próprio 3DS desbloqueado com o GodMode9, seguindo o guia de dump em
3ds.hacks.guide. Tanto um cartucho quanto uma cópia digital (eShop) funcionam, desde que sejam seus.
Para a atualização: se o Ultra Sun no seu 3DS já está na v1.2, é só fazer o dump da atualização
instalada; se não estiver, atualize o jogo no seu 3DS primeiro e depois faça o dump. Copie os dois
arquivos para o seu celular ou computador (um leitor de cartão SD funciona; no Android, você nem
precisa de um computador).

**Não tenho um 3DS. Ainda posso jogar?**
Não, sinto muito. O Stars Deluxe só funciona com uma cópia extraída do seu próprio 3DS, e não
podemos ajudar a conseguir o jogo de nenhum outro jeito.

**Com quais arquivos eu fico?**
- O **jogo**: um arquivo `.3ds` ou `.cci` de um cartucho, ou um `.cia` de uma cópia digital. Ele é
  grande, cerca de 3.6-4 GB.
- A **atualização v1.2**: sempre um `.cia`, de cerca de 67 MB, normalmente com "Update" e "v1.2" no
  nome.

Os dois precisam estar descriptografados.

**O meu arquivo de atualização diz v2.2.0. É o certo?**
Sim. Algumas ferramentas mostram a atualização v1.2 do Ultra Sun como versão 2.2.0. Esse é o arquivo
de que você precisa.

**Aparece "CIA is encrypted" ("o CIA está criptografado") ou "Encrypted applications are not
supported" ("aplicativos criptografados não são suportados").**
Esse arquivo ainda está criptografado. Descriptografe-o no seu próprio 3DS desbloqueado com o
GodMode9: aperte A no arquivo e depois em "Decrypt file (SD output)"; a cópia vai para `/gm9/out`.
Ou faça o dump de novo seguindo o guia de dump em 3ds.hacks.guide. O motivo: o post
[game loading changes](https://azahar-emu.org/blog/game-loading-changes/) do Azahar.

**Também preciso do Azahar ou de outro emulador?**
Não. O Stars Deluxe é um app próprio, com o emulador embutido. Baixe a versão para o seu aparelho
somente pela página de releases do projeto:

- Android: `StarsDeluxe-<version>.apk` (o APK é tudo de que você precisa)
- Mac: `StarsDeluxe-<version>-macos-arm64.zip`
- Windows: `StarsDeluxe-<version>-windows.zip`
- iPhone / iPad: `StarsDeluxe-0.1.0-beta.26-ios.ipa` (só na beta.26; as releases seguintes chegam
  pelo **Check for update** (Verificar atualização) do app), ou `StarsDeluxe-<version>.starsmod` para
  o app do TestFlight

O arquivo `SHA256SUMS` da página de releases é uma lista de checksums para conferir o seu download;
você não precisa dele para jogar.

## 2. Instalando a atualização v1.2

**Como eu instalo a atualização v1.2?**
- **Android:** termine a configuração inicial e depois, na tela inicial do app, **Options (…) >
  Install CIA file** (Opções (…) > Instalar arquivo CIA) e escolha a sua atualização v1.2. Deixe
  cerca de 1 GB livre e espere a mensagem de sucesso. Quando a atualização estiver instalada, o
  Stars Deluxe inicia o Ultra Sun sozinho.
- **Mac e Windows:** **File > Install Game Update...** (Arquivo > Instalar atualização do jogo...) e
  escolha o `.cia` da atualização (ou arraste o `.cia` para a janela). Depois adicione o seu jogo e
  inicie-o.

Veja [Instalação no Android](PLAYING.pt-BR.md#instalação-no-android),
[no macOS](PLAYING.pt-BR.md#instalação-no-macos-apple-silicon) e
[no Windows](PLAYING.pt-BR.md#instalação-no-windows-versão-da-comunidade).

**Não encontro o Install CIA file.**
Você provavelmente ainda está na configuração inicial. Escolha a sua pasta **Applications**
(Aplicativos), toque em **Next** (Próximo) e termine a configuração; a opção fica em **Options (…)**
na tela inicial do app.

**Toquei para instalar e nada parece acontecer.**
No Android, o progresso da instalação aparece como uma notificação. Se você não vir nenhuma, o Stars
Deluxe não tem permissão para enviar notificações: ative-as em Settings > Apps > Stars Deluxe >
Notifications (Configurações > Apps > Stars Deluxe > Notificações) do Android. A instalação continua
de qualquer jeito, então fique nessa tela e espere a mensagem de sucesso. Se ela foi interrompida, é
só instalar de novo.

**Posso só copiar a atualização para uma pasta?**
Não. Copiar o `.cia` para algum lugar não o instala. Ele precisa passar pelo **Install CIA file**
(Android) ou pelo **File > Install Game Update...** (Mac e Windows).

**O meu jogo também é um .cia. O que eu faço com ele?**
Um jogo `.cia` também precisa ser instalado: instale primeiro o jogo, do mesmo jeito que a
atualização, e depois instale a atualização v1.2. O jogo precisa de muito mais espaço livre que a
atualização. Um jogo `.3ds` ou `.cci` nunca é instalado: ele só vai na sua pasta de jogos.

**Windows: instalei a atualização, mas o Stars Deluxe ainda não a reconhece.**
Confira se você a instalou dentro do Stars Deluxe, e não em um Azahar comum: os dois guardam os
dados em pastas separadas. Se você criou uma pasta `user` ao lado de `Stars Deluxe.exe` (uma
instalação portátil), é lá que o Stars Deluxe guarda os dados dele.

**Como eu sei se funcionou?**
Você vai ver a tela de título do Stars Deluxe com céu noturno e música própria. Se o jogo comum
iniciar no lugar dela, a atualização não está instalada (veja a seção 4).

## 3. O jogo não aparece

**Instalei a atualização, mas não aparece nenhum jogo na lista.**
A atualização v1.2 sozinha nunca aparece como jogo. A lista mostra o próprio arquivo do jogo:

- No Android, coloque o arquivo do seu jogo (`.3ds`, `.cci` ou `.cxi`) direto na pasta que você
  escolheu como **Applications**, não dentro de um zip nem de uma subpasta. Depois toque em **Select
  Applications Folder** (Selecionar pasta de aplicativos) e escolha essa pasta de novo, para que a
  lista seja lida de novo.
- Se o seu jogo for um `.cia`, ele precisa ser instalado primeiro (veja a seção 2).
- O arquivo precisa estar descriptografado: um jogo criptografado não aparece nem inicia.

**O Android diz "Can't use this folder" ("Não é possível usar esta pasta").**
O Android não deixa os apps usarem o topo do armazenamento. Abra a sua pasta (por exemplo,
`StarsDeluxe` para a pasta de usuário, ou a pasta com o seu jogo para **Applications**) e escolha-a
de dentro dela.

**Qual pasta eu escolho como pasta de usuário?**
Crie uma pasta nova chamada `StarsDeluxe` no topo do seu armazenamento e use essa. Não use a pasta
`3ds` do Azahar, senão os dois apps vão compartilhar saves e configurações.

**Mac / Windows: como eu adiciono o meu jogo?**
Adicione-o à lista de jogos. No Windows, clique duas vezes na lista de jogos vazia para adicionar a
pasta que tem o seu jogo, ou abra o arquivo com **File > Load File...** (Arquivo > Carregar
arquivo...). Um jogo `.cia` é instalado em vez disso (veja a seção 2) e depois aparece na lista.

**Fica parado no logo do céu noturno ou em "Starting..." ("Iniciando...").**
O jogo está carregando: espere um ou dois minutos. No Windows, "Not Responding" ("Não Respondendo")
também pode só querer dizer que ele ainda está ocupado carregando.

**O jogo inicia, mas fica em uma tela preta.**
As causas mais comuns, em ordem:

1. A atualização v1.2 não está instalada, ou o arquivo que você instalou não era a atualização v1.2
   do Ultra Sun (veja a seção 4).
2. O jogo ou a atualização ainda está criptografado (veja a seção 1).
3. Windows: o **New 3DS mode** (modo New 3DS) está desligado (veja a seção 9).
4. O dump está incompleto ou danificado: faça o dump de novo do seu próprio 3DS.

Se não for nenhuma dessas, envie um log (seção 11).

## 4. "Couldn't confirm the v1.2 update"

**No Android, apareceu "Couldn't confirm the v1.2 update" ("Não foi possível confirmar a atualização
v1.2"). O que isso quer dizer?**
O app não encontrou a atualização v1.2 do Ultra Sun onde o emulador a instala, então o Ultra Sun
pode rodar como v1.0 (uma tela preta ao iniciar). Ele mostra isso quando o app abre, ou logo depois
que você instala um arquivo que não era a atualização. Na maioria das vezes, esse arquivo era o
próprio jogo. A atualização é um `.cia` próprio, de cerca de 67 MB, normalmente com "Update" e
"v1.2" no nome. Um arquivo de vários GB é o jogo: coloque esse na sua pasta de jogos, ele não
precisa ser instalado. Depois instale a atualização com **Install CIA file**, e o Stars Deluxe
inicia sozinho. Se você tem certeza de que a atualização está instalada, **Start anyway** (Iniciar
mesmo assim) inicia o jogo (ele aparece quando o seu jogo está na lista).

**Instalei um arquivo de 67 MB e ainda aparece isso.**
Confira se é a atualização do **Ultra Sun**. A atualização do Ultra Moon tem o mesmo tamanho, mas
não funciona com o Ultra Sun. Você pode conferir na sua pasta de usuário do Stars Deluxe, em
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/0004000e/`:

- uma pasta chamada `001b5000` é a atualização do Ultra Sun (a certa);
- `001b5100` é a atualização do Ultra Moon (não funciona).

Dentro de `001b5000/content`, o arquivo `.app` da atualização v1.2 do Ultra Sun tem exatamente
70.115.328 bytes.

**E "The v1.2 update can't be read" ("Não foi possível ler a atualização v1.2")?**
A atualização foi instalada, mas o conteúdo dela ainda está criptografado, ou não está em um formato
que o emulador consiga abrir, então o jogo rodaria como v1.0. Instale uma cópia da atualização que
funcione com **Install CIA file** (ela substitui esta). A melhor é a extraída do seu próprio 3DS.
Quando o seu jogo está na lista, a mensagem também oferece **Start anyway** (Iniciar mesmo assim),
para quando você tem certeza de que a atualização está boa.

**O jogo mostra "Stars Deluxe is not active." ("O Stars Deluxe não está ativo.")**
A mensagem completa é "Stars Deluxe is not active. It needs the Pokemon Ultra Sun v1.2 update.
Install the update in the app, then start the game again." ("O Stars Deluxe não está ativo. Ele
precisa da atualização v1.2 do Pokemon Ultra Sun. Instale a atualização no app e depois inicie o
jogo de novo.") Enquanto isso, o jogo comum continua rodando. Instale a sua atualização v1.2 (seção
2), mesmo que a lista de jogos já mostre ver. 1.2, e depois inicie o jogo de novo.

**Mac / Windows: como eu confiro se a atualização está mesmo instalada?**
Inicie o jogo uma vez e depois abra `usum-onescreen.log` na pasta `sdmc` da sua pasta de dados do
Stars Deluxe (Windows: `%APPDATA%\Stars Deluxe\sdmc\`). A primeira linha dele diz **v2080** quando a
atualização funcionou e **v0** quando não funcionou. Se ainda disser v0, confira a pasta e o tamanho
da atualização como acima. Se parecerem certos, feche o app, apague a pasta
`title\0004000e\001b5000` e instale uma cópia nova da atualização, extraída do seu próprio 3DS.

## 5. Região: só USA

**De qual versão do jogo eu preciso?**
**Pokémon Ultra Sun (USA)** com a atualização v1.2 dele. Cópias de outras regiões, como a versão
europeia, não ativam o Stars Deluxe.

**Funciona com Ultra Moon, Sun ou Moon?**
Não. Só o Pokémon Ultra Sun funciona. Com outro jogo, o app o roda como um jogo comum, com o layout
original de duas telas e sem os menus HD. Se você tem os dois jogos, faça o dump do Ultra Sun.

**Posso usar uma ROM hack do Ultra Sun?**
Não. O Stars Deluxe foi feito para o Ultra Sun sem modificações, com a atualização v1.2; uma hack
provavelmente quebraria os menus ou nem ativaria o Stars Deluxe.

**Posso jogar em outro idioma?**
Você pode escolher o idioma do jogo quando começa um jogo novo, e o texto do próprio jogo (nomes,
diálogos, descrições) segue esse idioma. Os menus HD estão traduzidos para espanhol, francês, alemão,
italiano e português do Brasil e também seguem o idioma do jogo; alguns dos textos mais novos ainda
aparecem em inglês. O jogo não tem português, então, para ter os menus em português, coloque
`language = pt-BR` em `usum-onescreen.ini`. Se você joga em japonês, coreano ou chinês, os menus HD
ficam em inglês.

## 6. Botões e controles

**Como eu uso a segunda tela do AYN Thor?**
O Stars Deluxe foi feito para jogar em uma tela só: tudo o que fica na tela de baixo do 3DS é
redesenhado na tela principal, então a tela pequena do Thor não é usada. Se você precisar da própria
tela de baixo do jogo, aperte **L + R** para mostrá-la na tela principal (alterna entre desligada,
pequena e grande).

**Os meus botões na tela não aparecem.**
Eles aparecem sozinhos em um celular sem controle. Com um gamepad (um portátil como o AYN Thor, ou
um controle conectado), eles ficam escondidos. Para ativá-los você mesmo, aperte **Back** (Voltar)
(ou deslize a partir da borda da tela) durante o jogo para abrir o menu lateral e depois **Overlay
Options > Show Controller Overlay** (Opções de sobreposição > Mostrar sobreposição do controle). A
mesma chave os esconde de novo.

**Um botão fica cortado na borda da tela, ou os botões atrapalham.**
No mesmo menu lateral, **Overlay Options** deixa você mover, redimensionar e deixar mais
transparentes os botões na tela; **Reset Overlay** (Redefinir sobreposição) os coloca de volta onde
estavam no começo. **On-screen controls over menus** (Controles na tela sobre os menus), também nas
opções da sobreposição, define se os botões ficam por cima dos menus HD (ligado por padrão).

**Os botões embutidos do meu portátil (AYN Thor, Retroid e outros) não funcionam.**
Mapeie-os em **Settings > Gamepad** (Configurações > Gamepad) (aperte cada botão quando for
pedido). Confira também se a sua pasta de usuário do Stars Deluxe é a própria pasta `StarsDeluxe`, e
não a pasta `3ds` do Azahar: se os dois apps compartilham uma pasta, eles compartilham as
configurações, inclusive os controles.

**Posso usar um controle no Mac ou no Windows?**
Sim, controles de Xbox e outros funcionam. Configure o seu em **Controls > Input** (Controles >
Entrada) das configurações: no Windows **Emulation > Configure...** (Emulação > Configurar...), no
Mac **Stars Deluxe > Settings...** (Stars Deluxe > Configurações...) (Cmd+,).
Você também pode jogar com o teclado.

**O que cada botão faz?**
A tabela completa está em [Controles](PLAYING.pt-BR.md#controles). Os que os jogadores mais
perguntam:

- **X**: o menu. **R + Y** no overworld: salvamento rápido.
- **L + R** (teclado do Mac: **F9**): mostra a própria tela de baixo do jogo.
- **ZL**: toca a tela de baixo onde está o cursor; o C-stick move o cursor.
- Pokémon Refresh: segure **ZL** e mova o C-stick para fazer carinho ou escovar; **Y** abre a
  bandeja de Poké Bean; **B** sai.

**Posso tocar na tela do celular?**
Na maioria das telas HD, sim: comandos de batalha e golpes, o X menu, a Party e os botões do
Summary, a Bag, as caixas do PC, as listas da Pokédex, as lojas e mais. A lista completa está em
[Limitações conhecidas](PLAYING.pt-BR.md#limitações-conhecidas). No resto, use os botões na tela. O
jogo roda só na horizontal.

## 7. Desempenho: resolução, Vulkan vs. OpenGL, perfis

**Qual deve ser a velocidade?**
O overworld roda a 60 fps; batalhas e menus rodam aos 30 fps do próprio jogo, como no jogo original.
O overworld a 60 fps precisa de cerca do dobro da potência do original, e é por isso que um celular
intermediário pode parecer lento.

**Está com lag. O que ajuda mais?**
Tente nesta ordem e depois reinicie o jogo:

1. Diminua a resolução: **Settings > Graphics > Internal Resolution** (Configurações > Gráficos >
   Resolução interna) para 1x ou 2x (Mac e Windows: **Graphics > Enhancements** (Gráficos >
   Melhorias) nas configurações).
2. Desligue o filtro de textura (o Anime4K também).
3. Coloque `fps60 = off` em `usum-onescreen.ini` para ter os 30 fps originais do jogo em tudo. O
   arquivo fica na pasta `sdmc` da sua pasta de usuário do Stars Deluxe (Android:
   `StarsDeluxe/sdmc/usum-onescreen.ini`; Windows: `%APPDATA%\Stars Deluxe\sdmc\`). Com
   `fps60 = off`, o clock da CPU emulada pode baixar para 100%.

O overworld a 60 fps (`fps60 = field`) precisa do clock da CPU emulada em 200% e de uma resolução de
4x ou menos. Veja [Configurações](PLAYING.pt-BR.md#configurações-usum-onescreenini) e
[Desempenho](PLAYING.pt-BR.md#desempenho-ayn-thor-resolução-4x).

**Vulkan ou OpenGL?**
Use o que rodar melhor no seu aparelho.

- **Android:** **Settings > Graphics > Graphics API** (Configurações > Gráficos > API gráfica). O
  Vulkan costuma ir bem em celulares e portáteis com Snapdragon (Adreno). Em celulares com Mali
  (muitos chips MediaTek), teste os dois e fique com o mais rápido. Se o app fechar **enquanto o jogo
  estiver rodando** no Vulkan, ele troca para o OpenGL ES sozinho e avisa (Android 11 ou mais
  recente); fechar o app você mesmo antes da hora não faz mais isso. Você pode voltar na mesma
  configuração.
- **Windows:** **Emulation > Configure... > Graphics** (Emulação > Configurar... > Gráficos). O
  Vulkan costuma ser o mais rápido. Em chips gráficos mais antigos, o OpenGL pode ser o que
  funciona; se uma inicialização no Vulkan fechar o app, a próxima usa o OpenGL e avisa.

**Por que o app escolheu configurações baixas no meu celular?**
O Stars Deluxe escolhe as configurações gráficas iniciais de acordo com o aparelho. Celulares com
GPU abaixo da categoria do AYN Thor (Adreno mais antigas, Mali mais antigas, PowerVR) começam em 2x
(1x nos mais fracos) sem filtro de textura, alguns no OpenGL ES, e celulares mais modestos começam
com o overworld aos 30 fps do próprio jogo. Um valor que você mesmo definir continua valendo. Veja
[Especificações recomendadas](PLAYING.pt-BR.md#especificações-recomendadas).

**O mundo 3D fica pixelado, não em HD.**
A parte em HD são os menus e as telas de batalha. O mundo 3D segue a resolução do emulador: aumente
a **Internal Resolution** (tente 2x ou 3x) e ligue um filtro de textura se o seu aparelho aguentar.

**Rostos e roupas têm manchas pretas ou blocos.**
Ative **Settings > Graphics > Accurate Multiplication** (Configurações > Gráficos > Multiplicação
precisa) (Mac e Windows: **Graphics > Advanced > Accurate multiplication** (Gráficos > Avançado >
Multiplicação precisa) nas configurações) e reinicie o jogo. Isso pode deixar o jogo um pouco mais
lento em alguns celulares.

**Dá umas travadas na primeira vez que vou a um lugar novo.**
O emulador está montando shaders na primeira vez que vê um efeito. Fica mais suave conforme você
joga, e os mesmos lugares e batalhas ficam mais rápidos na segunda vez. A primeira batalha contra
Pokémon selvagem depois de abrir o app também pode travar rapidinho.

**A música toca devagar.**
Isso quer dizer que o jogo está rodando um pouco abaixo da velocidade total: o emulador deixa o som
mais lento em vez de deixá-lo chiar. Diminua a resolução ou coloque `fps60 = off`.

**Tem um desfoque ou uma névoa suave no overworld.**
Isso é o próprio desfoque de profundidade de campo do jogo, não um bug; ele só aparece mais nas
resoluções altas. Se você vir uma borda fantasma ao longo das bordas da tela, `edge_blur = off` em
`usum-onescreen.ini` pula o desfoque de borda do jogo (experimental).

## 8. Saves: passando de um aparelho para outro

**Onde fica o meu save?**
É um único arquivo chamado `main`, na pasta do app, em
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/`. Para abrir a pasta:

- **Android:** toque e segure no jogo e escolha **Open Save Data Folder** (Abrir pasta de dados
  salvos).
- **Mac e Windows:** na lista de jogos, clique com o botão direito no Ultra Sun e escolha **Open >
  Save Data Location** (Abrir > Local dos dados salvos).

**Como eu passo o meu save para outro aparelho?**
1. No aparelho novo, inicie o jogo uma vez e salve, para que a pasta de save exista.
2. Feche o Stars Deluxe nos dois aparelhos.
3. Faça uma cópia do `main` que já está no aparelho novo e depois copie o seu `main` por cima dele.
4. Inicie o jogo e escolha Continue (Continuar).

Os saves passam entre as versões de Android e de Mac, e a pasta de save é a mesma no Windows. Passos
completos: [Traga o seu próprio save](PLAYING.pt-BR.md#traga-o-seu-próprio-save).

**Posso continuar o meu save do 3DS?**
Sim, com um backup do seu próprio save de Ultra Sun feito com um gerenciador de saves como o
Checkpoint ou o JKSM. É o mesmo arquivo único `main` (445.440 bytes), não precisa converter nada.
Precisa ser um save de Ultra Sun: Ultra Moon é outro jogo.

**Posso levar o meu save de volta para o 3DS?**
O save continua sendo um save normal de Ultra Sun: o Stars Deluxe muda o que você vê, nunca o
arquivo de save. Copie o `main` da mesma pasta e restaure-o com o seu gerenciador de saves.
Restaurar em um 3DS de verdade ainda não foi testado, então guarde o backup original do seu 3DS até
ter conferido o jogo no console.

**Os save states também passam?**
Passe o save do jogo (`main`), não os save states. Um save state fica preso à build do Stars Deluxe
que o criou, então uma build mais nova pode não carregá-lo.

**Atualizar o Stars Deluxe apaga o meu save?**
Não. Os seus saves ficam na sua pasta de usuário, não no app: instale o APK novo por cima do antigo
(não desinstale antes), substitua o app no Mac ou descompacte a nova versão do Windows por cima da
pasta antiga. Mesmo assim, faça backup do `main` antes de cada atualização.

**Posso usar o save de outra pessoa?**
Não. Nunca baixe nem compartilhe saves de outras pessoas.

## 9. Mac, Windows e iPhone / iPad

**Quais Macs funcionam?**
Um Mac com Apple silicon (M1 ou mais recente) e macOS 13.4 (Ventura) ou posterior. Macs com Intel
não são suportados.

**Mac: ele não abre.**
O app não é assinado por uma conta de desenvolvedor da Apple, então a primeira abertura é bloqueada:
abra System Settings > Privacy & Security (Ajustes do Sistema > Privacidade e Segurança) e clique em
"Open Anyway" ("Abrir Mesmo Assim") abaixo da mensagem sobre o Stars Deluxe (ela aparece depois que
você tenta abrir o app uma vez). O macOS pergunta mais uma vez depois que você substitui o app por
uma versão nova. Se o macOS disser que o app "is damaged" ("está danificado"), rode
`xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` no Terminal. Se ele ainda fechar
sozinho, veja em [Instalação no macOS](PLAYING.pt-BR.md#instalação-no-macos-apple-silicon) o
relatório de falhas e o log que devem ser anexados.

**Existe uma versão para Windows?**
Sim: uma versão da comunidade feita pelo HXW (Waysel07 no GitHub). Ela precisa de Windows 10 ou 11
de 64 bits e de uma GPU com Vulkan ou OpenGL 4.3. É um app próprio (o Azahar com o mod já embutido),
então não coloque o zip nem os arquivos dele na pasta `mods` ou `load` do Azahar. Descompacte-o onde
quiser (por exemplo, em `C:\Games`) e abra `Stars Deluxe.exe`. Ela foi menos testada que as versões
de Android e Mac. Passos:
[Instalação no Windows](PLAYING.pt-BR.md#instalação-no-windows-versão-da-comunidade).

**O Windows diz "Windows protected your PC" ("O Windows protegeu o computador"), ou o meu antivírus
o bloqueia.**
A build não é assinada. No SmartScreen, clique em **More info > Run anyway** (Mais informações >
Executar assim mesmo) (só é preciso uma vez). Para um aviso do antivírus, confira o seu download com
o `SHA256SUMS` da página de releases e adicione uma exceção para a pasta do Stars Deluxe.

**Windows: o jogo fecha ou volta para o jogo comum depois de alguns segundos.**
Ative o **New 3DS mode**: **Emulation > Configure... > System** (Emulação > Configurar... > Sistema)
(o Stars Deluxe também pede isso se ele estiver desligado). O Ultra Sun também pode ter uma
configuração própria: clique com o botão direito nele na lista de jogos > **Properties**
(Propriedades) > **System**. O Stars Deluxe precisa da memória extra do New 3DS.

**Windows: como eu jogo em tela cheia?**
Aperte **F11**; F11 ou Esc sai da tela cheia.

**Windows: onde ficam os meus arquivos?**
Em `%APPDATA%\Stars Deluxe` (cole isso na barra de endereço do Explorador de Arquivos), separados de
qualquer Azahar que você tenha. Uma pasta `user` ao lado de `Stars Deluxe.exe`, criada antes da
primeira abertura, guarda tudo ao lado do exe.

**Roda no Linux ou no Steam Deck?**
Não oficialmente. Jogadores relataram a versão do Windows funcionando pelo Proton, e o app de
Android no Waydroid com **Graphics API: OpenGL ES**, mais lento do que em um celular. Veja
[Sem suporte, mas relatado como funcionando](PLAYING.pt-BR.md#sem-suporte-mas-relatado-como-funcionando).

**Posso jogar no iPhone ou no iPad?**
Sim, com o app da comunidade feito pelo goldn3. Ele precisa do iOS 16 ou mais recente. Há duas formas
de instalar:

- **TestFlight, sem computador:** instale o app Stars Emulator pelo TestFlight e depois importe nele o
  `StarsDeluxe-<version>.starsmod` da release.
- **Sideload:** instale o `StarsDeluxe-0.1.0-beta.26-ios.ipa` (o app Stars Deluxe) da página da
  release beta.26 com a sua própria ferramenta de sideload. O mod já vem incluído, e as releases
  seguintes chegam pelo **Check for update** (Verificar atualização) do app.

O link do TestFlight e o guia completo, passo a passo, estão no canal #ios-installation-guide do Discord.

**Como levo meu save para o iPhone ou iPad?**
Abra o jogo uma vez e feche. Toque e segure no jogo e escolha **Import Save**, ou
**Import from Browser** para enviar o save de um computador na mesma rede Wi-Fi.

**A versão para iPhone / iPad precisa de JIT?**
Ela roda muito melhor com o JIT ligado. No iOS 27, o app consegue ativá-lo sozinho: pareie uma vez
com o código que ele mostra e ative o LocalDevVPN; na primeira vez, ele baixa a imagem de disco de
desenvolvedor da Apple (cerca de 20 MB). Em iOS mais antigos, use o StikDebug.

## 10. Mystery Gift: os servidores estão offline

**Posso usar o Mystery Gift?**
Não pela internet: a Nintendo desligou os servidores online do 3DS em abril de 2024, então o Mystery
Gift pela internet não consegue se conectar e não há nada para resgatar. Veja
[Limitações conhecidas](PLAYING.pt-BR.md#limitações-conhecidas).

**Vocês podem compartilhar Pokémon de evento ou presentes?**
Não. O Stars Deluxe não inclui nem compartilha nenhum arquivo do jogo, e isso inclui presentes.

**Posso usar o QR Scanner?**
No Android, não: o app não tem suporte a câmera. No Mac e no Windows deve funcionar, mas não foi
testado: salve o código QR como imagem e depois, em **System > Camera** (Sistema > Câmera) nas
configurações, defina **Camera Image Source** (Fonte de imagem da câmera) como **Still Image**
(Imagem estática) e escolha o arquivo. O botão QR Scanner continua no menu X.

## 11. Como enviar um log

**Onde eu reporto um bug?**
Na página de Issues do GitHub deste projeto (o formulário "Bug report" ("Relatório de bug")), ou
em #bug-reports no Discord (para o Windows, coloque "Windows" no título). Não para o Azahar: os
desenvolvedores dele não dão suporte a esta build modificada. Diga qual é o aparelho, a versão do
app, o que você fez e o que viu; uma captura de tela ou um clipe curto ajuda.

**Android: como eu pego os logs?**
Com o jogo rodando, aperte **Back** (ou deslize a partir da borda da tela) para abrir o menu do jogo
e escolha **Export logs** (Exportar logs). Ele salva um único zip, `report-<date>-<time>.zip`, na
pasta `reports` dentro da sua pasta de usuário do Stars Deluxe (abra-a com o app Arquivos do
celular). Ele contém os logs e as configurações, nenhum save. Poste esse zip.

**Android: o app fecha antes de eu conseguir chegar a esse menu.**
Envie os próprios arquivos da sua pasta de usuário do Stars Deluxe: `log/azahar_log.txt`,
`log/azahar_log.old.txt` e `sdmc/usum-onescreen.log`. Cada abertura move o log da última execução
para `.old`, então pegue-os logo depois do crash. Se o app fechou ao iniciar,
`log/azahar_log.crash.txt` é o que tem o crash.

**Mac: quais arquivos?**
`usum-onescreen.log` e `usum-onescreen.ini` de `~/Library/Application Support/Stars Deluxe/sdmc/`, e
`azahar_log.txt` da pasta `log/` dela. Se o app fechar sozinho, também a entrada "azahar" mais
recente dos Crash Reports (Relatórios de falhas) do app Console.

**Windows: quais arquivos?**
`%APPDATA%\Stars Deluxe\log\azahar_log.txt` e `%APPDATA%\Stars Deluxe\sdmc\usum-onescreen.log` (na
pasta `sdmc`, não ao lado do `.3gx`). Cole `%APPDATA%\Stars Deluxe` na barra de endereço do
Explorador de Arquivos para chegar lá.

**Reiniciei o jogo depois que o bug aconteceu.**
Os logs são reescritos a cada abertura, então copie-os antes de reiniciar quando puder.
`usum-onescreen.prev.log`, ao lado de `usum-onescreen.log`, é o log da sessão anterior.

**O que eu nunca devo anexar?**
Arquivos do jogo, saves do jogo de outra pessoa ou chaves.
