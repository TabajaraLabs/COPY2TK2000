# COPY2TK2000 – manual (v1.05, 23/12/2026)

*[English (v1.04)](COPY2TK2000_manual_v1.04_en.md)*

Gerenciador de arquivos do TK2000 para o TKProDOS, feito pela Tabajara Labs. As funções seguem as do Copy II Plus, mas o programa é **código próprio**, escrito para o TK2000 e todo em português. Ocupa 27 KB, num arquivo só (o original tem 28 KB).

**Situação:** arquivos, editor hexadecimal, impressão e funções de disco prontos e testados no TK2000 **simulado**, com os discos conferidos byte a byte. Falta o teste no TK2000 real, e a impressão ainda não foi testada com uma impressora de verdade, nem a formatação com uma unidade de disquete de verdade.

## Como abrir

O disco `COPY2TK2000_v1.05` (.po e .dsk) dá boot e cai no Bitsy Bye, com o COPY2TK2000 já selecionado: aperte RETURN. Do BASIC: `-COPY2TK2000`.

![Menu principal](telas/1_menu.png)

O menu mostra também a data e a hora do ProDOS (precisa de um relógio), a memória (`RAM 64K` ou `RAM 64K+EXPANSAO`) e se a impressora está ligada. Esses dados são lidos de novo cada vez que o menu aparece.

## Teclas

| Tecla | O que faz |
|---|---|
| Cima / baixo | Anda na lista (repete se ficar presa) |
| RETURN | Abre, marca, escolhe ou confirma |
| Direita | Entra na pasta |
| Esquerda | Volta: pasta de cima, lista de discos, menu |
| Letra | Pula para o próximo nome com aquela inicial (menos nas listas de marcar) |
| A | Nas listas de marcar: marca tudo ou desmarca tudo |
| G | Nas listas de marcar: executa |
| CTRL-P | Em qualquer hora: imprime uma cópia da tela |

Dá para usar tudo só com as setas e RETURN. Para executar sem a tecla G, suba até a primeira linha (`>> ...`) e aperte RETURN. Letras só são necessárias para digitar nomes.

Lista de marcar, com a linha de executar no alto:

![Marcando arquivos para copiar](telas/2_marcar.png)

## O que cada função faz

- **Catálogo e ver arquivos.** Nome, tipo, blocos e data. `*` antes do nome quer dizer travado. RETURN num arquivo mostra o conteúdo: texto para TXT, hexadecimal para os outros. A seta para a direita troca entre os dois. Ver é só ver: não muda nada no disco.
- **Copiar arquivos e pastas.** Marque os itens, execute, e escolha o disco e a pasta de destino. Pastas vão com tudo que têm dentro. Tipo, endereço, datas e trava são preservados. Se já existe um arquivo com o nome, você escolhe: substituir, substituir sempre, pular, dar outro nome ou parar.
- **Apagar.** Pede confirmação, com "NÃO" já selecionado. Pastas vão com tudo que têm dentro. Arquivo travado não é apagado.
- **Renomear arquivo ou disco.** Na lista de discos, RETURN renomeia o disco e a seta para a direita entra nele.
- **Travar ou destravar.** Um arquivo travado não pode ser apagado, renomeado nem gravado.
- **Criar pasta.** Escolha onde, confirme na primeira linha e digite o nome.

## Editor hexadecimal

São duas entradas no menu:

- **Editar arquivo (hexa):** escolha o disco, depois o arquivo.
- **Editar blocos do disco:** escolha o disco. Você enxerga o disco "cru", bloco por bloco (512 bytes cada), inclusive diretório e mapa.

![Editor de um arquivo travado (só leitura)](telas/3_editor.png)

À esquerda fica a posição (em hexadecimal), no meio os bytes (8 por linha) e à direita as mesmas posições como letras. A linha de baixo mostra o byte do cursor em hexadecimal, em decimal e como letra. Cada tela tem 128 bytes; um bloco tem 4 telas.

| Onde | Tecla | O que faz |
|---|---|---|
| Na grade | Setas | Andam pelos bytes; passando do fim, viram a tela e o bloco |
| Na grade | RETURN | Muda o byte do cursor |
| Na grade | 0 a 9, A a F | Já começa a digitar o valor (se a tecla funcionar) |
| Na grade | G | Grava (se a tecla funcionar) |
| Mudando o byte | Cima / baixo | Giram o dígito marcado (0 a F) |
| Mudando o byte | Esquerda / direita | Trocam de dígito |
| Mudando o byte | RETURN | Aceita |
| Mudando o byte | Esquerda no 1º dígito | Desiste |
| Em `>> OPCOES` | Esquerda / direita | Bloco anterior / seguinte |
| Em `>> OPCOES` | RETURN | Gravar, ir para um bloco, desfazer, imprimir, sair |
| Em `>> OPCOES` | Baixo | Volta para a grade |

Para chegar em `>> OPCOES`, suba até passar da primeira linha da primeira tela do bloco.

**Nada é gravado sozinho.** O byte alterado fica só na memória (aparece `ALTERADO`) até você escolher GRAVAR e confirmar; a resposta que já vem marcada é NÃO. Ao trocar de bloco ou sair com alterações, o programa pergunta se grava, descarta ou continua.

**Atenção ao editar blocos:** um byte errado no diretório ou no mapa pode estragar o disco inteiro. Treine numa cópia. No arquivo travado o editor só mostra (`SO LEITURA`), mas a edição de blocos não respeita a trava, porque trabalha abaixo dos arquivos. O editor não aumenta nem diminui o arquivo.

## Imprimir

![Menu de impressão](telas/4_imprimir.png)

Usa a **porta paralela do próprio TK2000**. A ROM do TK2000 não tem rotina de impressão, então o programa tem a dele.

| Opção | O que sai no papel |
|---|---|
| Catálogo de uma pasta | Nome, tipo, blocos e data |
| Catálogo com as subpastas | O mesmo, descendo em cada pasta |
| Arquivo como texto | O texto, com quebra em 80 colunas |
| Arquivo em hexadecimal | 16 bytes por linha, com as letras ao lado |
| Blocos do disco em hexa | Do bloco X ao bloco Y |
| Teste: cópia desta tela | A tela em modo gráfico |
| Fim de linha | CR + LF, ou só CR |

- **Fim de linha:** se as linhas saem umas sobre as outras, use CR + LF. Se sai uma linha em branco entre elas, use só CR.
- **Cópia da tela:** precisa de impressora compatível com **Epson** (modo gráfico `ESC K`). As outras opções servem para qualquer impressora de texto.
- **Parar:** segure a seta para a esquerda.
- **Impressora desligada:** depois de uns 15 segundos o programa avisa e volta. O aviso LIGADA/DESLIGADA vem do sinal "ocupada" da porta; sem cabo, a indicação pode não ser confiável.
- No editor hexadecimal, `>> OPCOES` também imprime o bloco ou a tela.

## Disco e diretório (novo na v1.04)

![Menu de disco](telas/5_disco.png)

- **Ordenar o diretório.** Por nome, tipo, data (mais novo primeiro) ou tamanho (maior primeiro). A ordem fica gravada no disco. Na pasta principal, o programa de boot continua em primeiro.
- **Escolher o programa de boot.** O ProDOS executa o primeiro arquivo `.SYSTEM` da pasta principal. Aqui você escolhe qual será; o primeiro da lista é o atual.
- **Recuperar arquivo apagado.** Escolha a pasta e o arquivo. O ProDOS não guarda o tamanho do nome apagado, então podem sobrar letras no fim (`COPYIIPLUS.8.44`): apague com a seta para a esquerda e aperte RETURN. O programa confere **todos** os blocos antes de gravar; se algum já foi usado por outro arquivo, ele recusa. Quanto antes recuperar, melhor.
- **Verificar o disco.** Lê todos os blocos e lista os que têm defeito. Não grava nada.
- **Formatar.** Disquete no drive: grava as 35 trilhas, cria o disco ProDOS e verifica. Disco rígido (slot 7): só recria o diretório e o mapa, e precisa já ser um disco ProDOS. O disco novo recebe o carregador de boot; para dar boot, copie `PRODOS` e um programa `.SYSTEM` para ele.

**Não desligue o TK2000 enquanto ele ordena, recupera ou formata.**

## Cuidados que o programa toma

- Confere se cabe **antes** de apagar o arquivo antigo do destino.
- Se a cópia falha no meio, apaga o pedaço que ficou.
- Não copia um arquivo sobre ele mesmo, nem uma pasta para dentro dela.
- Num erro, mostra o motivo e pergunta se continua.

## Limites

- Dois discos ligados com o mesmo nome: o ProDOS só enxerga um. Mude o nome de um deles.
- Ordenar: pastas de até 168 lugares (13 blocos).
- Até 200 itens mostrados por pasta. Copiar ou apagar a pasta inteira não tem esse limite.
- A cópia precisa dos dois discos ligados ao mesmo tempo. Trocar disquete num drive só ainda não.
- Nomes de arquivo: até 15 caracteres, só letras, números e ponto, começando por letra. Caminho completo: até 64.

## Próximas etapas

| Função (como no Copy II Plus) | Situação |
|---|---|
| Catálogo, copiar, apagar, renomear, travar, criar pasta | Pronto |
| Ver e editar arquivos e blocos em hexadecimal | Pronto |
| Imprimir | Pronto |
| Ordenar, programa de boot, recuperar, verificar, formatar | Pronto |
| Copiar disco inteiro, comparar, mapa do disco | Planejado |
| TKDOS 3.3: catálogo e cópia de arquivos de e para ProDOS | Planejado |
| Medir a velocidade do drive | Planejado |
| Editor de texto | Planejado |

## Histórico

- **v1.05 (23/12/2026):** ao ver um arquivo em hexadecimal, RETURN e as teclas 0 a F não mudam mais o byte. Na v1.04 dava para alterar e até gravar por ali, com confirmação. Para alterar, use *Editar arquivo (hexa)*.
- **v1.04 (22/12/2026):** ordenar, programa de boot, recuperar, verificar e formatar.
