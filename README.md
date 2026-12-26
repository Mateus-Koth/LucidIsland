<div align="center">

<img src="docs/icone.png" width="96" alt="Ícone do Ilhas">

# Ilhas

**A barra de tarefas do Windows 11 em duas ilhas de vidro.**

![Windows 11](https://img.shields.io/badge/Windows-11-2f7df6?style=flat-square)
![C++17](https://img.shields.io/badge/C%2B%2B-17-6a5cf5?style=flat-square)
![Um arquivo de 1,4 MB](https://img.shields.io/badge/um_arquivo-1%2C4_MB-a35bf0?style=flat-square)
![Sem instalação](https://img.shields.io/badge/instala%C3%A7%C3%A3o-nenhuma-e0569b?style=flat-square)

[**Baixar**](../../releases/latest) · [Recursos](#recursos) · [Atalhos](#atalhos-do-mouse) · [Dúvidas](#dúvidas) · [Compilar](#compilar)

<img src="docs/demo.gif" width="100%" alt="O mouse passa pelos ícones da ilha, que crescem. Aparecem as miniaturas das janelas abertas. Depois o painel de volume abre e a saída de som é trocada.">

</div>

O Ilhas coloca duas ilhas flutuantes no lugar da barra de tarefas. A do meio tem os seus apps. A da direita tem a bandeja, a rede, o volume, a bateria, a hora e a data. O vidro distorce e desfoca o que está atrás dele de verdade, e muda junto com o fundo.

A barra original não é modificada, só fica escondida. Fechou o Ilhas, ela volta.

## Baixar

1. Pegue o `.exe` na [versão mais recente](../../releases/latest).
2. Abra. Não tem instalador e não pede administrador.
3. Clique com o botão direito na ilha da direita e escolha **Personalizar…**

Para abrir junto com o Windows, ligue **Abrir ao iniciar o Windows** nesse mesmo menu.

> [!NOTE]
> O programa não tem assinatura digital, então o Windows pode avisar que não o conhece. Se preferir, [compile você mesmo](#compilar).

## Recursos

### Janelas ao vivo

Passe o mouse em um app aberto e veja as janelas dele antes de escolher. Clique em uma para ir até ela, ou no × para fechar.

<img src="docs/previas.png" width="100%" alt="Três janelas do navegador em miniatura, acima da ilha de apps">

### Tudo em um painel

<table>
<tr>
<td width="50%"><img src="docs/painel.png" alt="Painel com rede, Bluetooth, aparelhos, volume, brilho e bateria"></td>
<td width="50%"><img src="docs/som.png" alt="Página de som com três saídas e o volume de cada app"></td>
</tr>
<tr>
<td valign="top"><b>Painel rápido.</b> Rede, Bluetooth com a bateria dos aparelhos, volume, brilho e bateria. Um clique conecta o fone.</td>
<td valign="top"><b>Som.</b> Troque entre caixa, fone e TV, e ajuste o volume de cada app separado. Clique no ícone do app para deixar mudo.</td>
</tr>
</table>

### Oito estilos prontos

<table>
<tr>
<td align="center" width="50%"><img src="docs/estilo-vidro-liquido.png" alt=""><br>Vidro líquido</td>
<td align="center" width="50%"><img src="docs/estilo-retangular.png" alt=""><br>Retangular</td>
</tr>
<tr>
<td align="center"><img src="docs/estilo-dock-grande.png" alt=""><br>Dock grande</td>
<td align="center"><img src="docs/estilo-cristal.png" alt=""><br>Cristal</td>
</tr>
<tr>
<td align="center"><img src="docs/estilo-fosco.png" alt=""><br>Fosco</td>
<td align="center"><img src="docs/estilo-noite.png" alt=""><br>Noite</td>
</tr>
<tr>
<td align="center"><img src="docs/estilo-aurora.png" alt=""><br>Aurora</td>
<td align="center"><img src="docs/estilo-compacto.png" alt=""><br>Compacto</td>
</tr>
</table>

### Do seu jeito

<table>
<tr>
<td width="50%"><img src="docs/ajustes-vidro.png" alt="Aba Vidro e cor, com transparência, desfoque, refração, brilho, sombra e cores"></td>
<td width="50%"><img src="docs/ajustes-automatico.png" alt="Aba Automático, com um estilo para o dia e outro para a noite"></td>
</tr>
</table>

- **Vidro:** transparência, desfoque, refração, brilho da borda, sombra e cor.
- **Ícones:** tamanho, espaço e quanto crescem com o mouse, até 300%.
- **Itens:** mostre só o que você usa em cada ilha.
- **Predefinições:** guarde até 8 estilos seus. Dá para exportar em um arquivo `.ilhas` e mandar para um amigo.
- **Automático:** um estilo para o dia e outro para a noite, ou o vidro na cor do papel de parede.

Tudo muda na hora e fica salvo.

### Feito para jogar

O Ilhas percebe o que está na tela e gasta só o necessário.

| Situação | O que ele faz |
| --- | --- |
| Uso normal | Redesenha só quando algo muda atrás do vidro, a uns 30 quadros por segundo |
| Vidro em tempo real (opcional) | Acompanha as janelas que passam por trás da barra, na velocidade que você escolher, até o máximo da tela |
| Jogo em janela, ou com o Modo leve ligado | Congela o vidro e limita as animações a 60 quadros por segundo |
| Jogo em tela cheia | Some, para de desenhar e devolve memória |

O tempo real fica na aba **Sistema** e vem desligado. Ele só trabalha enquanto algo se mexe atrás da barra, e pode pausar sozinho quando o computador está na bateria.

Nos testes, com um programa em tela cheia, ele usou menos de 10 ms de processador em 10 segundos e cerca de 50 MB de memória. A medição foi feita em Wine, então o seu número pode variar.

## Atalhos do mouse

| Onde | Ação | Resultado |
| --- | --- | --- |
| App | Clique | Abre, traz para a frente ou minimiza |
| App | Clique do meio, ou <kbd>Shift</kbd> + clique | Abre outra janela |
| App | Botão direito | Lista as janelas, abre outra ou fecha |
| Miniatura | Clique do meio | Fecha a janela |
| Volume | Clique do meio | Liga ou desliga o mudo |
| Hora | Clique | Abre as notificações do Windows |
| Ilha da direita | Botão direito | Abre o menu do Ilhas |

## Dúvidas

<details>
<summary><b>Como eu fecho?</b></summary>
<br>

Botão direito na ilha da direita e **Fechar o Ilhas**. A barra do Windows volta na hora. Se o Ilhas travar ou for encerrado à força, um vigia bem leve traz a barra de volta.

</details>

<details>
<summary><b>Como eu removo de vez?</b></summary>
<br>

Desligue **Abrir ao iniciar o Windows**, feche o Ilhas e apague o `.exe`. Os ajustes ficam na pasta `%APPDATA%\Ilhas`, que você também pode apagar.

</details>

<details>
<summary><b>Por que as ilhas não aparecem nos meus prints?</b></summary>
<br>

O vidro precisa enxergar o que está atrás dele, e para isso as ilhas ficam fora de qualquer captura de tela. Se quiser que apareçam, ligue **Aparecer em capturas de tela** na aba Sistema. O vidro passa a usar só o papel de parede como fundo.

</details>

<details>
<summary><b>Ele envia algum dado meu?</b></summary>
<br>

Não. O Ilhas não acessa a internet. Os ajustes ficam só no seu computador.

</details>

<details>
<summary><b>O que ele ainda não faz?</b></summary>
<br>

- Aparece só no monitor principal e na parte de baixo da tela.
- A interface está só em português.
- A troca da saída de som usa uma parte interna do Windows, sem documentação oficial. Uma atualização do sistema pode quebrar essa função.

</details>

## Compilar

No Linux ou no WSL:

```sh
sudo apt install g++-mingw-w64-x86-64
sh compilar.sh
```

Sai um único `Ilhas.exe`, sem nenhuma DLL extra.

### Por dentro

É C++17 com a API do Windows, sem framework. O vidro é calculado no processador, só na área das ilhas:

```mermaid
flowchart LR
    A[Fundo atrás da ilha] --> B[Desfoque] --> C[Refração na borda] --> D[Cor, brilho e sombra] --> E[Ícones e textos] --> F[Tela]
```

<details>
<summary><b>O que tem em cada arquivo</b></summary>
<br>

| Arquivo | Conteúdo |
| --- | --- |
| `main.cpp` | Ilhas, painéis, estilo automático e laço principal |
| `glass.cpp`, `glass.h` | Motor do vidro |
| `ui.h` | Janela de personalização |
| `cfg.h` | Ajustes e estilos prontos |
| `peek.h` | Prévia das janelas |
| `mix.h` | Saída de som e volume de cada app |
| `bt.h` | Bluetooth |
| `dup.h` | Captura pela placa de vídeo, usada no tempo real |
| `sys.h` | Rede, volume, brilho e bateria |
| `apps.h`, `tray.h` | Apps fixados, janelas abertas e bandeja |
| `text.h`, `icons.h`, `common.h` | Textos, desenhos e funções comuns |

</details>

## Encontrou um problema?

Abra uma [issue](../../issues) contando o que aconteceu, a sua versão do Windows e, se der, com uma foto da tela. Ideias também são bem-vindas.

---

<sub>As imagens mostram o Ilhas rodando em Wine, com apps, janelas e aparelhos de exemplo. O cursor e o conteúdo das miniaturas foram colocados na montagem. Projeto independente, sem ligação com a Microsoft. Windows é marca da Microsoft.</sub>
