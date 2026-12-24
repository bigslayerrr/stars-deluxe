Translated from PLAYING.md at commit a4ebda2647e995a10c7d6df4bce4ce270c23d7b1

# Jogando Pokémon Stars Deluxe

Stars Deluxe é Pokémon Ultra Sun em uma única tela 16:9, com os menus redesenhados em HD. É
um projeto de fã não oficial e não contém nenhum arquivo do jogo: você precisa da sua própria cópia do jogo.

## Do que você precisa

- Um celular ou portátil Android (Android 10 ou mais recente), um Mac com Apple silicon ou um PC
  com Windows 10/11 de 64 bits (versão da comunidade feita pelo HXW: veja abaixo). No celular, os botões na tela
  fazem o papel de um controle (veja o passo 6 da instalação no Android); no Mac ou no PC, use um controle ou o
  teclado. Desenvolvido e testado no AYN Thor e em Macs da série M; outros aparelhos podem funcionar, mas
  não foram tão testados.
- Sua própria cópia de **Pokémon Ultra Sun (USA)**, extraída (dump) do seu próprio cartucho ou da sua própria compra digital, e
  a **atualização v1.2** dela, ambas descriptografadas. Elas não estão incluídas e nunca devem ser compartilhadas:
  o Stars Deluxe não fornece arquivos do jogo nem links para eles. Ultra Moon e outros jogos não
  funcionam: o app diz "Este não é o Pokémon Ultra Sun" (uma vez para cada jogo), e **Iniciar mesmo
  assim** inicia o jogo comum, sem o Stars Deluxe.
  Se o app disser "Este arquivo está criptografado, então o Stars Deluxe não consegue usá-lo" (ou, no
  celular, "Este arquivo do jogo ainda está criptografado"), descriptografe-o no seu próprio 3DS
  desbloqueado com o GodMode9: aperte A no arquivo, escolha "CIA image options" (para um arquivo `.3ds`
  ou `.cci`, "NCSD image options") e depois "Decrypt file". A cópia nova fica em `gm9/out` no cartão
  SD. Ou faça o dump de novo seguindo o guia de dump em 3ds.hacks.guide.
- O download do Stars Deluxe para o seu aparelho, somente pela página de releases do projeto:
  - Android: `StarsDeluxe-<version>.apk` (o `-android.zip` traz o mesmo app com este guia e o código
    fonte).
  - Mac: `StarsDeluxe-<version>-macos-arm64.zip`.
  - Windows: `StarsDeluxe-<version>-windows.zip`.

  Você não precisa do `usum-onescreen-<version>.3gx` avulso: os apps colocam o plugin no lugar
  sozinhos.

## Requisitos recomendados

- **Android**: Android 10 ou mais recente (64 bits), 6 GB de RAM ou mais. Funciona melhor em um
  Snapdragon com Adreno 730 ou mais recente (Snapdragon 8 Gen 1 em diante, o AYN Thor), ou com uma
  Mali-G710 ou mais recente / Immortalis. Adreno mais antigas, Mali mais antigas (a maioria dos celulares
  MediaTek mais baratos) e PowerVR funcionam, mas mais devagar: o app inicia neles em 2x (1x nos mais
  fracos) e, em alguns, com OpenGL ES.
  Em um celular lento, tente também menu X › Options › Em teste › Pokémon seguidor: Desligado (libera a
  memória e o tempo que o Pokémon que anda com você consome).
- **Mac**: Apple silicon (M1 ou mais recente), macOS 13.4 ou posterior. Macs com Intel não são
  suportados.
- **Windows** (versão da comunidade feita pelo HXW): Windows 10 ou 11 de 64 bits, uma GPU com Vulkan
  (o melhor) ou OpenGL 4.3.
- **Todos**: a sua própria cópia de Pokémon Ultra Sun (USA) e a atualização v1.2 dela, e cerca de 1 GB
  livre.

## Instalação no Android

1. Baixe `StarsDeluxe-<version>.apk` na página de releases. Permita que o seu gerenciador de arquivos ou
   navegador possa "install unknown apps" ("Instalar apps desconhecidos"), instale o app e depois, se quiser, desative essa permissão de novo.
   Se o Google Play Protect avisar sobre um app desconhecido, toque em **More details > Install
   anyway** (Mais detalhes > Instalar mesmo assim) (ou **Install without scanning**). O app não está na
   Play Store, então o Play Protect não o conhece.
2. Abra o Stars Deluxe: Get started (Começar), permita o acesso aos arquivos e depois **Select User Folder** (Selecionar pasta de usuário). No
   seletor, vá até o topo do seu armazenamento, crie uma pasta nova chamada `StarsDeluxe` e use-a.
   (O seletor pode abrir dentro da pasta de outro app, como a pasta `3ds` do Azahar: não
   use essa, senão os dois apps vão compartilhar saves e configurações.) Depois, **Applications** (Aplicativos): a
   pasta que tem o arquivo do seu jogo Ultra Sun (`.3ds` ou `.cci`). Se o seu jogo for um arquivo
   `.cia`, ele não aparece ali: instale-o com **Install CIA file** como no passo 3. Depois disso o app
   o inicia sozinho, como faz com um arquivo de jogo: não precisa tocar nele.
3. Instale a atualização v1.2: na tela inicial do app, **Options (…) > Install CIA file** (Opções (…) > Instalar arquivo CIA) e
   escolha o seu arquivo da atualização v1.2 (cerca de 67 MB; um arquivo de vários GB é o próprio
   jogo). Deixe cerca de 1 GB livre e espere. Quando a instalação termina, o app mostra o resultado em
   uma janela:
   - Deu certo: o app pergunta se você quer iniciar o jogo agora. Daí em diante, o jogo inicia
     sozinho toda vez que você abre o app.
   - O arquivo está criptografado: nada foi instalado. Descriptografe-o primeiro (veja "Do que você
     precisa") e depois instale a cópia descriptografada.
   - O arquivo não é válido: está danificado ou foi mal convertido. Faça o dump de novo.
   - A instalação parou: instale de novo.

   Enquanto a atualização não estiver instalada, o app fica na tela inicial. Não escolha **Iniciar
   mesmo assim** antes disso: sem a atualização, o jogo roda sem o Stars Deluxe.
4. Não precisa copiar mais nada: o app coloca o plugin do Stars Deluxe no lugar sozinho e o atualiza
   quando você instala uma versão mais nova do app. (Se depois você trocar o plugin por uma build sua,
   o app não mexe nela e avisa você. Para voltar, apague
   `sdmc/luma/plugins/00040000001B5000/usum-onescreen.3gx` na sua pasta de usuário e abra o app.)
5. Está funcionando? Você vai ver a tela de título do Stars Deluxe com céu noturno e música própria.
   Se o jogo comum iniciar no lugar dela, o Stars Deluxe mostra o motivo na tela (normalmente falta a
   atualização v1.2). Sem a atualização, tocar no jogo na lista faz o app perguntar primeiro:
   **Instalar a atualização**, **Iniciar mesmo assim** ou **Voltar**.
6. No celular, os botões na tela aparecem sozinhos quando nenhum controle está conectado. Se
   eles não aparecerem (alguns celulares informam ter um controle embutido), aperte **Back** (Voltar) (ou deslize a partir da
   borda da tela) durante o jogo para abrir o menu lateral e depois **Overlay Options > Show
   Controller Overlay** (Opções de sobreposição > Mostrar sobreposição do controle). Fica ativado daí em diante; a mesma chave os esconde de novo.
   Eles também aparecem sozinhos quando um controle é desconectado, e somem de novo quando ele volta.
   ZL, ZR e o C-stick (para o Mapa, o cursor de toque e o Pokémon Refresh) já vêm desde o início; se
   você jogou uma versão mais antiga, ative-os em **Overlay Options > Toggle Controls** (Opções de
   sobreposição > Ativar/desativar controles).

**Atualizando:** instale o APK novo por cima do antigo. Não desinstale antes. Seus saves ficam
na pasta `StarsDeluxe`; faça backup deles antes de cada atualização (veja abaixo).

## Instalação no macOS (Apple silicon)

Precisa de um Mac com Apple silicon (M1 ou mais recente) e macOS 13.4 (Ventura) ou posterior; Macs com Intel
não conseguem rodar esta build.

1. Descompacte `StarsDeluxe-<version>-macos-arm64.zip` e mova `Stars Deluxe.app` (que está na pasta
   descompactada) para Applications (Aplicativos).
2. O app não é assinado por uma conta de desenvolvedor da Apple, então o macOS bloqueia a primeira
   abertura:
   - Dê um duplo clique no app uma vez. O macOS diz que não consegue verificá-lo: clique em **Done**
     ou **Cancel** (não em Move to Trash).
   - Abra System Settings > Privacy & Security (Ajustes do Sistema > Privacidade e Segurança), role
     para baixo e clique em **Open Anyway** ("Abrir Mesmo Assim") abaixo da mensagem sobre o Stars
     Deluxe, e depois digite a sua senha. O botão só aparece depois dessa primeira tentativa, e só por
     cerca de uma hora.

   Só é preciso uma vez. (Se o macOS disser que o app "is damaged" ("está danificado"), rode
   `xattr -dr com.apple.quarantine "/Applications/Stars Deluxe.app"` no Terminal.)
3. Instale a atualização v1.2: **File > Install Game Update...** (Arquivo > Instalar atualização do jogo...) e escolha o `.cia` da atualização
   (ou arraste o `.cia` para a janela). Depois adicione o seu jogo: se a lista de jogos estiver vazia,
   dê um duplo clique nela e escolha a pasta com o seu arquivo do Ultra Sun. Dê um duplo clique no Ultra
   Sun para jogar. Se a atualização ainda não estiver instalada, o app se oferece para instalá-la
   primeiro e depois pergunta se você quer iniciar o jogo. O plugin é colocado no lugar
   automaticamente, como no Android.
4. O teclado já funciona de cara (as teclas ficam em "Controls" (Controles)); um controle precisa ser
   configurado uma vez: conecte-o, abra as configurações (**Stars Deluxe > Settings...** na barra de
   menus), vá em **Controls > Input** (Controles > Controle) e clique em **Auto Map** (Mapeamento
   Automático). Clique em OK, aperte o botão A (o da direita) do controle em até cinco segundos e depois
   clique em OK nas configurações.
5. Seus dados (saves, configurações) ficam em `~/Library/Application Support/Stars Deluxe`, separados
   de qualquer Azahar que você tenha.

**Atualizando (Mac):** feche o Stars Deluxe, substitua `Stars Deluxe.app` em Applications pelo
novo e abra-o (o macOS pode pedir "Open Anyway" mais uma vez). Seus saves e configurações continuam; o novo
plugin é colocado no lugar na primeira abertura.

Se ainda não abrir depois de "Open Anyway", confira o chip e a versão do macOS em Apple menu >
About This Mac (menu Apple > Sobre Este Mac). Se estiver tudo certo e o app fechar sozinho, os Crash Reports (Relatórios de falhas) do app Console
(a entrada "azahar" mais recente) e o `azahar_log.txt` de `~/Library/Application Support/Stars
Deluxe/log/` nos mostram o motivo: anexe os dois ao seu relato.

## Instalação no Windows (versão da comunidade)

> **Versão da comunidade feita pelo HXW.** O Stars Deluxe para Windows é um port da comunidade feito pelo HXW (Waysel07 no
> GitHub), não algo que planejamos fazer. O HXW criou o port e fez a maior parte do trabalho no Windows
> desde então: manter tudo em uma janela só, a correção da tela cheia, a interface HD aparecendo na captura
> de janela (OBS, transmissões no Discord) e o suporte a ultrawide 21:9. Ele foi menos testado que as versões de Android
> e Mac, então não está perfeito: se algo parecer errado, poste em #bug-reports com "Windows" no
> título e anexe o `azahar_log.txt` (veja abaixo).

Precisa de Windows 10 ou 11 de 64 bits e de uma GPU com OpenGL 4.3 ou Vulkan.

O Stars Deluxe para Windows é um app próprio (o Azahar com o mod já embutido), não um mod para um Azahar
que você já tenha: não coloque o zip nem os arquivos dele na pasta `mods` ou `load` do Azahar.

1. Descompacte `StarsDeluxe-<version>-windows.zip` onde quiser (por exemplo, em `C:\Games`) e abra
   `Stars Deluxe.exe`. Ele não é assinado, então o SmartScreen pode dizer "Windows protected your PC" ("O Windows protegeu o computador"):
   clique em **More info > Run anyway** (Mais informações > Executar assim mesmo). Só é preciso uma vez.
   Se em vez disso o **Smart App Control** (Controle de Aplicativo Inteligente) bloquear o app (não há
   botão Run anyway), o Windows não abre apps sem assinatura enquanto esse controle estiver ligado. O
   único jeito de contornar isso é desligá-lo em Windows Security > App & browser control (Segurança do
   Windows > Controle de aplicativos e do navegador): essa decisão é sua. Nós não temos como assinar o
   app.
2. Instale a atualização v1.2: **File > Install Game Update...** (Arquivo > Instalar atualização do
   jogo...) e escolha o `.cia` da atualização (ou arraste o `.cia` para a janela). Depois adicione o
   seu jogo: se a lista de jogos estiver vazia, dê um duplo clique nela e escolha a pasta com o seu
   arquivo do Ultra Sun. Dê um duplo clique no Ultra Sun para jogar. Se a atualização ainda não estiver
   instalada, o app se oferece para instalá-la primeiro e depois pergunta se você quer iniciar o jogo.
   O plugin é colocado no lugar automaticamente.
3. O teclado já funciona de cara (as teclas ficam em "Controls" (Controles)); um controle precisa ser
   configurado uma vez: conecte-o, abra **Emulation > Configure...** (Emulação > Configurar...), vá em
   **Controls > Input** (Controles > Controle) e clique em **Auto Map** (Mapeamento Automático). Clique
   em OK, aperte o botão A (o da direita) do controle em até cinco segundos e depois clique em OK nas
   configurações.
4. Seus dados (saves, configurações) ficam em `%APPDATA%\Stars Deluxe`, separados de qualquer Azahar que você
   tenha. Para guardar tudo ao lado do exe (uma instalação portátil), crie uma pasta chamada
   `user` ao lado de `Stars Deluxe.exe` antes da primeira abertura.

**Atualizando (Windows):** feche o Stars Deluxe, descompacte a nova versão (ela vem em uma pasta
própria, com o nome da versão) e abra o `Stars Deluxe.exe` que está dentro dela. Seus saves e
configurações continuam em `%APPDATA%\Stars Deluxe`; o novo plugin é colocado no lugar na primeira
abertura. Se ele fechar sozinho, anexe o `azahar_log.txt` de `%APPDATA%\Stars Deluxe\log\` ao seu
relato.

**Atualizando uma instalação portátil:** se você criou uma pasta `user` ao lado do exe, mova-a da pasta
da versão antiga para a nova, ao lado de `Stars Deluxe.exe`, antes da primeira abertura. Sem ela, o app
abre vazio, sem jogo e sem save. Nada se perde nesse caso: feche o app, mova a pasta e abra-o de novo. O
log fica em `user\log\`.

## Os dois lendários

No Stars Deluxe, o Cosmog do pós-jogo evolui para **Lunala** (Cosmoem no nível 53), então um mesmo save de Ultra
Sun pode ter Solgaleo e Lunala. Ferramentas de save como o PKHeX podem considerar esse Lunala impossível
no Ultra Sun, e o Pokémon Bank / HOME pode recusá-lo; no jogo, ele funciona como qualquer outro Pokémon.

## Lendários shiny

Os lendários e Ultra Beasts que você enfrenta (Necrozma, Solgaleo, os Tapus...) e presentes como
Type: Null podem ser shiny no Stars Deluxe: salve na frente de um deles e dê soft reset para caçar. Aperte
**Select** para abrir o menu do Stars Deluxe, onde **Chance shiny** define a chance por tentativa (1 em
8192, 4096 como no jogo original, 2048, 1365 como com o Shiny Charm, 1024 ou 512); o Shiny Charm
continua somando as tentativas extras dele por cima. O PKHeX pode considerar impossível um lendário
shiny; no jogo, ele é um Pokémon normal.

## Seu save

O jogo salva dentro da pasta do app, em
`sdmc/Nintendo 3DS/<zeros>/<zeros>/title/00040000/001b5000/data/00000001/main`.
Guarde uma cópia do `main` em um lugar seguro, principalmente antes de instalar uma atualização.

O Stars Deluxe também guarda algumas cópias sozinho. Toda vez que o jogo inicia e o seu save mudou, e
mais ou menos a cada meia hora em que você salva numa sessão longa, ele coloca uma cópia em
`save-copies/Ultra Sun/<date and time>/` dentro da pasta do app: as cinco últimas, e a última de cada um
dos últimos sete dias em que você jogou. Se o jogo disser que o seu save está corrompido, ou se algo der
errado, feche o Stars Deluxe, pegue o `main` da cópia que você quiser e coloque-o na pasta de save
acima, substituindo o que está lá. O `README.txt` em `save-copies` traz os passos. Essas cópias ficam
no mesmo aparelho, então continue guardando uma cópia sua em outro lugar.

## Traga o seu próprio save

Já está jogando Ultra Sun em um 3DS? Você pode continuar essa aventura no Stars Deluxe se
tiver um backup do **seu próprio** save, feito com um gerenciador de saves como o Checkpoint ou o JKSM. Um
backup de Ultra Sun é um único arquivo chamado `main` (445.440 bytes). O Stars Deluxe usa o mesmo
arquivo: não precisa converter nada. Nunca baixe nem compartilhe saves de outras pessoas.

**Antes de começar**

- Inicie o jogo no Stars Deluxe uma vez e salve, para que a pasta de save exista.
- Faça uma cópia do `main` que já está lá (o seu progresso no Stars Deluxe). Copiar o save do seu
  3DS por cima substitui esse arquivo.

**Android (AYN Thor e outros)**

1. Feche o Stars Deluxe.
2. Abra a pasta de save: no app, abra o menu do jogo e escolha **Open Save Data
   Folder** (Abrir pasta de dados salvos), ou navegue até
   `StarsDeluxe/sdmc/Nintendo 3DS/<long folder>/<long folder>/title/00040000/001b5000/data/00000001/`
   (os dois nomes de pasta longos são só zeros).
3. Copie o `main` do seu backup para essa pasta, substituindo o que já está lá.
4. Inicie o jogo. O Continue (Continuar) da tela de título carrega o seu treinador e a sua equipe.

**macOS**

1. Feche o Stars Deluxe.
2. Na lista de jogos, clique com o botão direito no Ultra Sun e escolha **Open > Save Data Location** (Abrir > Local de Dados Salvos) (ou use
   File > Open Stars Deluxe Folder > SDMC (Arquivo > Abrir pasta do Stars Deluxe > SDMC) e vá até `Nintendo 3DS/.../title/00040000/001b5000/data/00000001/`).
3. Copie o `main` do seu backup para lá, substituindo o que já está lá, e inicie o jogo.

**Windows**

1. Feche o Stars Deluxe.
2. Na lista de jogos, clique com o botão direito no Ultra Sun e escolha **Open > Save Data Location** (ou abra
   `%APPDATA%\Stars Deluxe\sdmc\Nintendo 3DS\` e vá até `.../title/00040000/001b5000/data/00000001/`).
3. Copie o `main` do seu backup para lá, substituindo o que já está lá, e inicie o jogo.

**Levando de volta para o seu 3DS.** O save continua sendo um save normal de Ultra Sun: o plugin do Stars Deluxe
muda o que você vê, nunca o arquivo de save. Copie o `main` da mesma pasta e
restaure-o com o seu gerenciador de saves. Guarde o backup original do seu 3DS até ter conferido o
jogo no console.

**O que foi testado** (27 Nov 2026, AYN Thor): um save de Ultra Sun de um console de verdade (US, jogo
v1.2), copiado como descrito acima, carregou com o treinador, a equipe e o tempo de jogo; salvar no Stars Deluxe
e copiar o arquivo de volta gerou um save válido que carregou de novo. Os saves também passam entre
as versões de Android e de Mac. Ainda não testado: restaurar em um 3DS de verdade, saves de cartuchos europeus
ou japoneses e saves da versão 1.0 do jogo. Use um save de Ultra Sun: Ultra Moon é
outro jogo e não é suportado.

## Controles

Tudo o que o jogo faz na tela de baixo (a de toque) está nos botões e na tela de cima.

**Teclado (Mac e Windows).** As dicas do jogo mostram os botões do 3DS. No teclado, eles são:

| Botão do 3DS | Tecla |
|---|---|
| A / B / X / Y | A / S / Z / X |
| L / R | Q / W |
| ZL / ZR | 1 / 2 |
| START / SELECT | M / N |
| Direcional | T (cima), F (esquerda), G (baixo), H (direita) |
| Circle Pad | setas |
| C-stick | I (cima), J (esquerda), K (baixo), L (direita) |

Então "B Voltar" é S, "segure Y" é X, e o menu do Stars Deluxe (Select) é N. Dá para mudar as teclas
nas configurações, em **Controls > Input** (Controles > Controle).

| Onde | Botão | O que faz |
|---|---|---|
| Cenas | Y segurado (cerca de meio segundo) | Pular cenas: avança até a próxima escolha; B para (veja abaixo) |
| Overworld (mapa) | X | Menu (uma barra à direita; o cenário continua visível) |
| Overworld | Y | Ride Pager |
| Overworld | R + Y | Salvamento rápido (um pequeno aviso "Salvo · hora" no canto superior direito) |
| Overworld | ZR | Mapa (o Rotom map do jogo, grande; dá para andar com ele aberto, B fecha) |
| Overworld | Cima (Mac: também um clique no jogo) | Falar com o Rotom quando aparecer "Rotom quer conversar"; Esquerda / Direita escolhem as respostas |
| Batalha | Direcional | Comandos em um losango: cima Lutar, direita Bag, baixo Fugir, esquerda Pokémon |
| Batalha, golpes | Direcional, A | Os golpes no mesmo losango; A usa o que estiver destacado |
| Batalha, golpes | L | A descrição do golpe |
| Batalha, golpes | R | Z-Power, Mega Evolution ou Ultra Burst (Necrozma com Ultranecrozium Z) liga/desliga (o nome do Z-Move aparece acima) |
| Bag | L / R | Bolso |
| Party (equipe), PC | Y | Mover um Pokémon / os detalhes dele |
| PC | L / R | Caixa anterior / próxima; segurando, continua passando (uma caixa a cada giro da animação do próprio jogo) |
| Pokémon Refresh | ZL segurado + C-stick | Fazer carinho: a mão acaricia o Pokémon |
| Pokémon Refresh | Y | Abre / fecha a bandeja de Poké Bean |
| Pokémon Refresh | Esquerda / Direita, A | Com a bandeja aberta: a mão vai até um feijão, A dá para o Pokémon |
| Pokémon Refresh | X, depois Esquerda / Direita, A | Trocar de Pokémon (A no escolhido) |
| Pokémon Refresh | B | Fechar a bandeja ou sair |
| Em qualquer lugar | L + R (teclado: F9; fn + F9 em um MacBook) | Mostra a própria tela de baixo do jogo (alterna entre desligada, pequena e grande; desligada e grande nas páginas de batalha HD); no Poké Finder, na câmera do Photo Club e no Mantine Surf, só F9, já que lá L/R são do jogo |
| Em qualquer lugar | ZL | Toca a tela de baixo onde está o cursor (o C-stick move o cursor) |

As poucas telas do jogo que ainda não têm versão HD mostram a tela de baixo em uma janela
sozinhas; L + R faz isso manualmente.

**Pular cenas.** Em uma cena, segure Y por cerca de meio segundo (um anel vai enchendo enquanto você
segura). O jogo então responde cada mensagem por você e passa rápido pelos passos da cena, então nada
fica para trás: você ganha os mesmos itens e termina no mesmo lugar. Ele para sozinho em cada escolha
(sim / não, uma lista) e quando você precisa digitar um nome, para que essas decisões continuem sendo
suas; aperte B para parar e assistir. Em batalhas ele não faz nada. Para mudar: menu X > Options >
Pular cenas (Segurar; Apertar: um toque em Y; ou Desligado), ou `cutscene_skip` no arquivo de
configurações.

**Inkay → Malamar** precisa do console de cabeça para baixo enquanto o Inkay sobe de nível (Lv. 30+). No Android,
vire o aparelho de cabeça para baixo; ele usa o sensor de movimento de verdade. No computador (Mac ou Windows),
segure o botão direito do mouse sobre a imagem do jogo, arraste reto para cima uns 160 px (um quarto de volta; arrastar mais
não tem problema, a inclinação para ali) e continue segurando enquanto dá a Rare Candy para o Inkay ou vence a
batalha que faz ele subir de nível. Se ele não evoluir, tente o mesmo arrastando reto para baixo.

## Configurações (`usum-onescreen.ini`)

Lidas quando o jogo inicia. As mais úteis:

- `party_bar = menu` (padrão, `[battle]`): a barra da equipe embaixo do seu Pokémon na batalha só aparece
  enquanto você escolhe um comando (ela também sai do caminho durante os ataques); `always` a deixa sempre visível,
  `off` nunca a mostra (o comando Pokémon continua listando a sua equipe).
- `battle_size = small` (padrão, `[battle]`; medium até a beta.29): desenha a interface da
  batalha (placas, barra da equipe, menus de comandos e golpes, mensagens) a 80 %, cada parte em direção
  ao seu próprio canto. `medium` desenha em tamanho cheio, `extra_small` a 65 %. `minimal` desenha uma
  barra fina por Pokémon no lugar das placas: nome, nível, HP (com os números do seu lado), um indicador
  de status e a estrela de shiny; sem tipos, mudanças de atributos nem barra da equipe. Também está nas
  Options do jogo (menu X > Options), como "Tamanho da batalha" (Médio / Pequeno / Bem pequeno /
  Mínimo), abaixo das configurações do próprio jogo. Um arquivo de configurações que ainda esteja no
  padrão antigo (medium) passa para small uma vez, na primeira vez que a beta.29 ou mais nova
  inicia; se você escolher Médio de novo, ele fica assim.
- `fps60 = field` (padrão): 60 quadros por segundo enquanto você anda pelo overworld (batalhas,
  menus, eventos e andar em um Pokémon do Ride Pager continuam a 30, como o jogo foi feito). Isso roda a lógica do jogo com o dobro da frequência,
  então precisa do clock da CPU emulada do app em 200% e da resolução em 4x ou menos (ambos os
  padrões do app; 6x ou mais fica abaixo de 60 até no Thor, e o OpenGL é mais lento que o Vulkan
  lá); a 100%, o Thor só conseguiu 35-39 fps. `fps60 = off` para os 30 originais do jogo.
- `edge_blur = on` (padrão) ou `off` (experimental): o desfoque suave do jogo nas bordas da tela;
  nas resoluções mais altas do emulador, ele aparece como uma borda fantasma. `off` o pula (novo; avise a gente
  se algo parecer errado com ele).
- `fps60_player = smooth` (padrão) ou `steady`: com os 60 fps ligados, os membros do seu próprio personagem se movem
  a 60 também; `steady` os mantém nos 30 do próprio jogo (a câmera e o movimento continuam a 60), se você
  preferir esse visual.
- `follower = off` (padrão, `[display]`) ou `on`: o primeiro Pokémon da sua equipe anda atrás de você
  no overworld (não quando você está montado nem na água). Desligado libera a memória dele; menu X >
  Options > Pokémon seguidor liga e desliga durante o jogo (ele volta para a Poké Ball, ou sai dela).
- `cutscene_skip = hold` (padrão), `press` ou `off`: segurar Y em uma cena para pulá-la (veja "Pular
  cenas" em Controles), um toque em Y, ou nunca.
- `instant_text`, `battle_messages`, `battle_bars`: textos e batalhas mais rápidos.
- `glyphs`: os ícones dos botões (3ds, xbox, playstation, nintendo).
- `save_key`, `pc_key`, `map_key`, `panel_key`, `touch_key`: os atalhos acima.

Apague o arquivo para voltar aos padrões.

## Limitações conhecidas

- Os recursos que usavam os servidores da Nintendo (GTS, Wonder Trade, Battle Spot) não existem mais.
- QR Scanner: o app de Android não tem acesso à câmera, então lá o scanner não vê nada. No Mac e no
  Windows, as configurações de câmera do emulador (System > Camera, Camera Image Source: Still Image
  (Sistema > Câmera, Origem da imagem da câmera: Imagem Estática)) podem mostrar ao scanner um QR code
  salvo como arquivo de imagem; nós mesmos não testamos isso.
- Algumas telas pouco usadas ainda são as do próprio jogo, mostradas em uma janela: o seletor de Shape da
  busca da Pokédex, as ilhas do Poké Pelago, o Photo Album (os menus dele no canto,
  a foto visível), o Pokémon Refresh e o Rotom map.
- No celular, a maioria das telas HD ainda não aceita toque. Os toques funcionam nos comandos de batalha,
  golpes, alvos, lista de Pokémon e Bag, no menu X, no Ride Pager, nas Options, no aprendizado de golpes, na Party (a lista e as opções dela), na Bag (toque em um item, toque de novo para abri-lo;
  as metades do nome do bolso trocam de bolso), na caixa de mensagem do overworld (como A) e nas
  listas de escolha, e no teclado HD de nomes; no resto da batalha e do
  overworld, um toque não faz nada (use os botões na tela, veja o passo 6 da instalação no Android; com a tela de baixo do jogo mostrada com
  L + R, os toques funcionam nela). O jogo roda
  só na horizontal.
- A tela HD do PC é a visualização de Pokémon. O modo de itens e a Battle Box são os do próprio jogo:
  aperte L + R para mostrar a tela do jogo, e então X alterna entre os três (Pokémon, itens,
  Battle Box); L + R de novo quando terminar.
- O + do Ride Pager (uma montaria no direcional) também é definido na própria tela do jogo: L + R e depois toque em +.
- Abrir a Pokédex leva uns 4 segundos; a maior parte disso é a própria animação de abertura do jogo.
- Os menus HD estão traduzidos para espanhol, francês, alemão, italiano e português do Brasil (pela
  comunidade; agradecimentos abaixo). Eles seguem o idioma do seu jogo; para português, coloque
  `language = pt-BR` no usum-onescreen.ini. Textos de menu adicionados depois da última tradução
  aparecem em inglês até serem traduzidos, e os outros idiomas do jogo ficam com os menus em inglês.
- Quando um Pokémon é enviado, a câmera pode cortar enquanto ele ainda está no meio do salto (um Pokémon grande por
  um quadro) ou depois que um pequeno já caiu abaixo do close. Isso é o timing do próprio jogo.
- As batalhas foram conferidas contra selvagens, SOS, contra treinadores em simples e duplas, em uma Battle Royal
  (cujas quatro barrinhas de HP são as do próprio jogo) e nas batalhas Multi da Battle Tree
  (onde você escolhe os alvos na própria tela do jogo, mostrada no canto). Com dois adversários, os cartões de alvo
  dizem o quanto o golpe escolhido é eficaz considerando só o tipo (uma habilidade como Levitate não é
  levada em conta), e só adversários podem ser escolhidos como alvo pelos cartões HD (a própria tela do jogo,
  com L + R, pode escolher o seu parceiro como alvo).
- Telas que não têm versão HD mostram a própria tela do jogo grande (o mapa do Fly); o Pokémon
  Refresh, o Photo Album, os mapas e a Festival Plaza a mostram centralizada.

## Reportando bugs

Reporte bugs do Stars Deluxe na página de Issues do GitHub deste projeto (o formulário "Bug report" ("Relatório de bug")), não para o
Azahar nem para o plugin USUM One Screen: os desenvolvedores deles não dão suporte a esta build modificada.
Diga qual é o aparelho, a versão do app, o que você fez e o que viu; uma captura de tela ajuda. Inclua os
logs: no Android, com o jogo rodando, aperte Back (ou deslize a partir da borda da tela) para abrir
o menu do jogo e escolha **Exportar logs**. Ele salva um único zip, chamado `report-<date>-<time>.zip`,
na pasta `reports` dentro da pasta que você escolheu como pasta de usuário do Stars Deluxe (abra-a
com o app Arquivos do celular; ela contém os logs e as configurações, nenhum save). Se o app fechar antes
de você conseguir chegar a esse menu, envie os próprios arquivos: `log/azahar_log.txt` e
`log/azahar_log.old.txt` na sua pasta de usuário do Stars Deluxe (cada abertura move o log da última execução para
`.old`, então pegue-os logo depois do crash), além de `sdmc/usum-onescreen.log`. No macOS,
anexe `usum-onescreen.log` e `usum-onescreen.ini` de
`~/Library/Application Support/Stars Deluxe/sdmc/` e `azahar_log.txt` da pasta `log/` dela.
Reiniciou o jogo depois do bug? `usum-onescreen.prev.log`, ao lado de `usum-onescreen.log`, é o
log da sessão anterior (a partir da beta.10).
Nunca anexe nem coloque links para arquivos do jogo, saves do jogo de outra pessoa ou chaves.

## Sem suporte, mas relatado como funcionando

- **Steam Deck / PC com Linux com Waydroid** (um testador, 2 de dezembro): só inicia com **Settings >
  Graphics > Graphics API: OpenGL ES** (Configurações > Gráficos > API gráfica: OpenGL ES) (com Vulkan ele fecha ao iniciar). O app de Android roda lá
  por meio de tradução ARM, então espere que fique mais lento do que em um celular ou portátil. Botões: mapeie-os
  em Settings > Controls (Configurações > Controles) (aperte cada botão quando for pedido; um teclado ou os controles do Deck,
  do jeito que o Waydroid os apresenta, devem funcionar da mesma forma).

## Desempenho (AYN Thor, resolução 4x)

O overworld roda a 60 fps (59.5-59.7 medidos nos testes de regressão no Thor); batalhas
e menus rodam aos 30 fps do próprio jogo. A primeira batalha contra Pokémon selvagem depois de abrir o app pode
travar rapidinho no começo (o emulador prepara o código da batalha uma vez); os encontros seguintes
começam sem travar. Mais de setenta testes de 30 minutos e uma sessão de 38.8 horas
passaram sem lentidão se acumulando. Em celulares com GPU abaixo da categoria do Thor
(Adreno abaixo de 730, Mali mais antigas, PowerVR), o app inicia em 2x sem filtro de textura; um
valor que você mesmo definir continua valendo. Se o seu aparelho estiver com dificuldade, primeiro diminua a resolução para 1x ou 2x nas configurações do app
(um Switch rodando Android passou de uns 15 para 25-30 fps assim); `fps60 = off` em
`usum-onescreen.ini` dá os 30 fps originais do jogo em tudo. Desligar o Pokémon que segue você
(menu X > Options > Pokémon seguidor, ou `follower = off`) também ajuda.

## Obrigado, beta testers

Obrigado aos beta testers do Discord do Stars Deluxe: os seus relatos, clipes e logs estão
por trás de muitas das correções em cada release.

- **HXW (Waysel07)**, por criar a versão para Windows e todas as correções para Windows desde então.
- **Dowflamingow**, pela tradução dos menus para o francês.
- **Duet**, pelas traduções dos menus para espanhol, alemão, italiano e português do Brasil.
