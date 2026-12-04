{
  Planets, not Balls: export the records the plugin needs to a small text file, so they can be read
  without uploading the game's huge files.

  Writes "PNB_Records.txt" next to SF1Edit.exe:
    - every image-space modifier (IMAD): form ID, editor ID
    - every photo mode feature (PMFT): every field, including which modifier it points to
    - atmospheres (ATMO): every field of the first 3 and of any with "Akila" in the editor ID;
      form ID and editor ID of the rest
  Only the winning version of each record.

  Run without the window, through MO2 (so it sees the load order):
    SF1Edit.exe -sf1 -autoload -script:"PNB_ExportRecords.pas" -autoexit
  Or from SF1Edit: right-click any record > Apply Script > PNB_ExportRecords.
}
unit PNB_ExportRecords;

var
  sl: TStringList;
  done: boolean;

procedure Dump(e: IInterface; indent: string);
var
  i: integer;
  c: IInterface;
begin
  for i := 0 to Pred(ElementCount(e)) do begin
    c := ElementByIndex(e, i);
    sl.Add(indent + Name(c) + ' = ' + GetEditValue(c));
    if ElementCount(c) > 0 then
      Dump(c, indent + '  ');
  end;
end;

procedure ExportSignature(sig: string; full: integer; keyword: string);
var
  f, g, r: IInterface;
  i, j, n, shown: integer;
  id: string;
begin
  sl.Add('');
  sl.Add('==== ' + sig + ' ====');
  shown := 0;
  n := 0;
  for i := 0 to Pred(FileCount) do begin
    f := FileByIndex(i);
    g := GroupBySignature(f, sig);
    if not Assigned(g) then
      Continue;
    for j := 0 to Pred(ElementCount(g)) do begin
      r := ElementByIndex(g, j);
      if Signature(r) <> sig then
        Continue;
      if not IsWinningOverride(r) then
        Continue;
      Inc(n);
      id := IntToHex(GetLoadOrderFormID(r), 8);
      sl.Add(sig + ' ' + id + ' ' + EditorID(r) + ' | ' + GetElementEditValues(r, 'FULL') + ' | ' + GetFileName(f));
      if (full < 0) or (shown < full) or ((keyword <> '') and (Pos(LowerCase(keyword), LowerCase(EditorID(r))) > 0)) then begin
        Inc(shown);
        Dump(r, '    ');
      end;
    end;
  end;
  sl.Add(sig + ': ' + IntToStr(n) + ' record(s)');
end;

function Initialize: integer;
begin
  sl := TStringList.Create;
  done := false;
  Result := 0;
end;

function Process(e: IInterface): integer;
begin
  Result := 0;
  if done then
    Exit;
  done := true;
  ExportSignature('IMAD', 0, '');
  ExportSignature('PMFT', -1, '');
  ExportSignature('ATMO', 3, 'akila');
end;

function Finalize: integer;
begin
  if not done then begin
    ExportSignature('IMAD', 0, '');
    ExportSignature('PMFT', -1, '');
    ExportSignature('ATMO', 3, 'akila');
  end;
  sl.SaveToFile(ProgramPath + 'PNB_Records.txt');
  AddMessage('Planets, not Balls: wrote ' + ProgramPath + 'PNB_Records.txt');
  sl.Free;
  Result := 0;
end;

end.
